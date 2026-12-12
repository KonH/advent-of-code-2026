{-# LANGUAGE BangPatterns #-}
{-# LANGUAGE ScopedTypeVariables #-}
-- | Day 12: Unfathomable Workshop (optimized set).
--
-- Same model as the baseline (a symmetric 4x4 door-to-door distance matrix per room type and level), computed like
-- the C++ version, imperatively in 'ST' over unboxed arrays:
--
-- * Structure once, weights per level: per room a graph over "door points" (one node per doorway between
--   neighbouring sub-blocks plus the block's four doors), an edge per connected door pair of a sub-block with
--   weight "matrix entry + 1"; outer side doorways dropped (triangle inequality), dead ends peeled off, degree-2
--   chains contracted into edges carrying the list of matrix entries they sum. Rebuilt only when the connectivity
--   patterns of the sub-blocks change.
-- * Shortest-path trees are reused: Dijkstra (packed Int keys in an unboxed binary heap) runs only when there is
--   no tree yet or the old tree fails its certificate (distances recomputed along the tree, every non-tree edge
--   checked both ways).
-- * Only sources Top, Bottom, Left for connected pairs (symmetry); the top level needs only root Left -> Right.
module Solution (Input (..), parse, part1, part2, solve, solveReference, expansions) where

import Control.DeepSeq (NFData (..))
import Control.Monad (forM_, unless, when)
import Control.Monad.ST (ST, runST)
import Data.Array (Array)
import qualified Data.Array as A
import Data.Array.Base (unsafeAt, unsafeFreeze, unsafeRead, unsafeWrite)
import Data.Array.ST (STArray, STUArray, newArray, runSTUArray)
import Data.Array.Unboxed (UArray, accumArray, bounds, listArray, (!))
import Data.Bits (countLeadingZeros, shiftL, shiftR, testBit, (.&.), (.|.))
import qualified Data.ByteString.Char8 as BS
import qualified Data.ByteString.Unsafe as BU
import Data.STRef (modifySTRef', newSTRef, readSTRef, writeSTRef)
import qualified Data.Set as Set
import Data.Word (Word8)

-- | All room types in flat arrays: room r's grid of room indices is names[r*n*n ..], its mundane diagram
-- open[r*n*n ..] (1 = floor); root = index of room 'T' (-1 if missing).
data Input = Input {inRooms :: !Int, inN :: !Int, inRoot :: !Int, inNames :: !(UArray Int Int), inOpen :: !(UArray Int Int)}

instance NFData Input where
  rnf (Input {}) = () -- every field is strict and unboxed

inf :: Int
inf = maxBound `div` 4

expansions :: Int
expansions = 8

pairTab :: UArray Int Int
pairTab = listArray (0, 15) [-1, 0, 1, 2, 0, -1, 3, 4, 1, 3, -1, 5, 2, 4, 5, -1]

pairOf :: Int -> Int -> Int
pairOf a b = pairTab `unsafeAt` (a * 4 + b)
{-# INLINE pairOf #-}

splitOn :: BS.ByteString -> BS.ByteString -> [BS.ByteString]
splitOn pat s = case BS.breakSubstring pat s of
  (a, b)
    | BS.null b -> [a]
    | otherwise -> a : splitOn pat (BS.drop (BS.length pat) b)

-- | Split at the headers, whitespace-split each block (handles CR LF and blank lines), fill flat arrays.
parse :: BS.ByteString -> Input
parse text
  | rooms == 0 = Input 0 0 (-1) (listArray (0, -1) []) (listArray (0, -1) [])
  | not valid = error "rooms must be n x n, all of the same size"
  | otherwise = Input rooms n (idx ! fromEnum 'T') names open
  where
    chunks = drop 1 (splitOn (BS.pack "Room \"") text)
    heads = map BS.head chunks
    bodies = map (drop 1 . BS.words) chunks
    rooms = length heads
    n = case bodies of
      (b : _) -> length b `div` 2
      [] -> 0
    nn = n * n
    valid = all (\b -> length b == 2 * n && all ((== n) . BS.length) b) bodies
    idx :: UArray Int Int
    idx = accumArray (\_ v -> v) (-1) (0, 255) [(fromEnum h, r) | (r, h) <- zip [0 ..] heads]
    fill :: (Word8 -> Int) -> ([BS.ByteString] -> [BS.ByteString]) -> UArray Int Int
    fill f sel = runSTUArray $ do
      a <- newArray (0, rooms * nn - 1) 0
      forM_ (zip [0 ..] bodies) $ \(r, ls) ->
        forM_ (zip [0 ..] (sel ls)) $ \(i, l) ->
          loop 0 n $ \j -> unsafeWrite a (r * nn + i * n + j) (f (BU.unsafeIndex l j))
      pure a
    names = fill (\c -> let q = idx `unsafeAt` fromIntegral c in if q < 0 then error "unknown room name" else q) (take n)
    open = fill (\c -> if c == 46 then 1 else 0) (drop n)

loop :: Int -> Int -> (Int -> ST s ()) -> ST s ()
loop !i !e f = when (i < e) (f i >> loop (i + 1) e f)
{-# INLINE loop #-}

data Graph = Graph
  { gPat :: !(UArray Int Int), -- patterns of the distinct grid rooms this graph was built for
    gJ :: !Int,
    gTerm :: !(UArray Int Int),
    gComp :: !(UArray Int Int),
    gOut :: !Int,
    gE :: !Int,
    gEu, gEv, gToff, gTerms, gAoff, gAnb, gAed :: !(UArray Int Int)
  }

-- | Shortest-path tree: nodes in Dijkstra order (without the source), parent, parent edge; non-tree edges.
data Tree = Tree !Int !(UArray Int Int) !(UArray Int Int) !(UArray Int Int) !(UArray Int Int)

copyOut :: forall s. STUArray s Int Int -> Int -> ST s (UArray Int Int)
copyOut src k = do
  dst <- newArray (0, max 0 k - 1) 0 :: ST s (STUArray s Int Int)
  loop 0 k $ \i -> unsafeRead src i >>= unsafeWrite dst i
  unsafeFreeze dst

-- | Fewest steps across the map after the given number of recursive expansions (-1 if there is no path).
solve :: Input -> Int -> Int
solve inp ex
  | inRoot inp < 0 || inN inp == 0 = -1
  | or [inOpen inp `unsafeAt` (r * nn + d) == 0 | r <- [0 .. inRooms inp - 1], d <- doors] = solveReference inp ex
  | otherwise = runST (solveST inp ex)
  where
    n = inN inp
    nn = n * n
    m = n `div` 2
    doors = [m, (n - 1) * n + m, m * n, m * n + n - 1]

solveST :: forall s. Input -> Int -> ST s Int
solveST inp ex = do
  let n = inN inp
      nn = n * n
      rc = inRooms inp
      names = inNames inp
      m = n `div` 2
      h = n * (n - 1)
      dCount = 2 * h + 4
      termDp t = 2 * h + t
      distinct :: Array Int (UArray Int Int)
      distinct = A.listArray (0, rc - 1) [mk r | r <- [0 .. rc - 1]]
        where
          mk r =
            let seen = accumArray (\_ v -> v) False (0, rc - 1) [(names `unsafeAt` (r * nn + c), True) | c <- [0 .. nn - 1]] :: UArray Int Bool
                qs = [q | q <- [0 .. rc - 1], seen ! q]
             in listArray (0, length qs - 1) qs
      dpOf :: UArray Int Int
      dpOf =
        listArray
          (0, 4 * nn - 1)
          ( concat
              [ [ if i > 0 then h + (i - 1) * n + j else (if j == m then termDp 0 else -1),
                  if i < n - 1 then h + i * n + j else (if j == m then termDp 1 else -1),
                  if j > 0 then i * (n - 1) + j - 1 else (if i == m then termDp 2 else -1),
                  if j < n - 1 then i * (n - 1) + j else (if i == m then termDp 3 else -1)
                ]
              | i <- [0 .. n - 1],
                j <- [0 .. n - 1]
              ]
          )
      isTerm v = v >= 2 * h
      levels = ex + 1
  -- scratch
  nb <- newArray (0, 6 * dCount - 1) 0 :: ST s (STUArray s Int Int)
  nt <- newArray (0, 6 * dCount - 1) 0 :: ST s (STUArray s Int Int)
  cnt <- newArray (0, dCount - 1) 0 :: ST s (STUArray s Int Int)
  deg <- newArray (0, dCount - 1) 0 :: ST s (STUArray s Int Int)
  dead <- newArray (0, dCount - 1) 0 :: ST s (STUArray s Int Int)
  jid <- newArray (0, dCount - 1) 0 :: ST s (STUArray s Int Int)
  stack <- newArray (0, 8 * dCount) 0 :: ST s (STUArray s Int Int)
  jnode <- newArray (0, dCount - 1) 0 :: ST s (STUArray s Int Int)
  compOf <- newArray (0, dCount - 1) 0 :: ST s (STUArray s Int Int)
  seu <- newArray (0, 3 * dCount) 0 :: ST s (STUArray s Int Int)
  sev <- newArray (0, 3 * dCount) 0 :: ST s (STUArray s Int Int)
  stoff <- newArray (0, 3 * dCount + 1) 0 :: ST s (STUArray s Int Int)
  sterms <- newArray (0, 3 * dCount) 0 :: ST s (STUArray s Int Int)
  wArr <- newArray (0, 3 * dCount) 0 :: ST s (STUArray s Int Int)
  pre <- newArray (0, 3 * dCount + 1) 0 :: ST s (STUArray s Int Int)
  dist <- newArray (0, dCount) inf :: ST s (STUArray s Int Int)
  par <- newArray (0, dCount) 0 :: ST s (STUArray s Int Int)
  ped <- newArray (0, dCount) 0 :: ST s (STUArray s Int Int)
  heap <- newArray (0, 6 * dCount + 2) 0 :: ST s (STUArray s Int Int)
  isTreeA <- newArray (0, 3 * dCount) 0 :: ST s (STUArray s Int Int)
  oV <- newArray (0, dCount) 0 :: ST s (STUArray s Int Int)
  oP <- newArray (0, dCount) 0 :: ST s (STUArray s Int Int)
  oE <- newArray (0, dCount) 0 :: ST s (STUArray s Int Int)
  oN <- newArray (0, 3 * dCount) 0 :: ST s (STUArray s Int Int)
  graphs <- newArray (0, rc - 1) Nothing :: ST s (STArray s Int (Maybe Graph))
  trees <- newArray (0, 3 * rc - 1) Nothing :: ST s (STArray s Int (Maybe Tree))

  let -- level 0: BFS in the mundane diagram from doors Top, Bottom, Left (targets > source), early exit
      mundane r wa pa = do
        let s = n + 2
            o = inOpen inp
            door = listArray (0, 3) [s + m + 1, n * s + m + 1, (m + 1) * s + 1, (m + 1) * s + n] :: UArray Int Int
            openP = runSTUArray $ do
              a <- newArray (0, s * s - 1) 0
              loop 0 n $ \i -> loop 0 n $ \j -> unsafeWrite a ((i + 1) * s + j + 1) (o `unsafeAt` (r * nn + i * n + j))
              pure a
        d <- newArray (0, s * s - 1) (-1) :: ST s (STUArray s Int Int)
        q <- newArray (0, s * s - 1) 0 :: ST s (STUArray s Int Int)
        loop 0 6 $ \p -> unsafeWrite wa (6 * r + p) inf
        unsafeWrite pa r 0
        loop 0 3 $ \a -> do
          loop 0 (s * s) $ \i -> unsafeWrite d i (-1)
          unsafeWrite d (door `unsafeAt` a) 0
          unsafeWrite q 0 (door `unsafeAt` a)
          let go !qh !qt !left = when (qh < qt && left > 0) $ do
                v <- unsafeRead q qh
                dv <- unsafeRead d v
                found <- newSTRef left
                loop (a + 1) 4 $ \b -> when (door `unsafeAt` b == v) $ do
                  let p = pairOf a b
                  cur <- unsafeRead wa (6 * r + p)
                  when (cur == inf) $ do
                    unsafeWrite wa (6 * r + p) dv
                    unsafeRead pa r >>= unsafeWrite pa r . (.|. (1 `shiftL` p))
                    modifySTRef' found (subtract 1)
                let try u !t = if openP `unsafeAt` u == 1
                      then do
                        du <- unsafeRead d u
                        if du < 0 then unsafeWrite d u (dv + 1) >> unsafeWrite q t u >> pure (t + 1) else pure t
                      else pure t
                t1 <- try (v - s) qt
                t2 <- try (v + s) t1
                t3 <- try (v - 1) t2
                t4 <- try (v + 1) t3
                left' <- readSTRef found
                go (qh + 1) t4 left'
          go 0 1 (3 - a)

      build r pat = do
        loop 0 dCount $ \v -> unsafeWrite cnt v 0
        loop 0 nn $ \c -> do
          let q = names `unsafeAt` (r * nn + c)
              bits = pat `unsafeAt` q
          when (bits /= 0) $ forM_ [(0, 1), (0, 2), (0, 3), (1, 2), (1, 3), (2, 3)] $ \(a, b) -> do
            let p = pairOf a b
                x = dpOf `unsafeAt` (c * 4 + a)
                y = dpOf `unsafeAt` (c * 4 + b)
                t = q * 6 + p
            when (testBit bits p && x >= 0 && y >= 0) $ do
              cx <- unsafeRead cnt x
              unsafeWrite nb (6 * x + cx) y >> unsafeWrite nt (6 * x + cx) t >> unsafeWrite cnt x (cx + 1)
              cy <- unsafeRead cnt y
              unsafeWrite nb (6 * y + cy) x >> unsafeWrite nt (6 * y + cy) t >> unsafeWrite cnt y (cy + 1)
        -- peel dead ends (degree <= 1, not a door of the block)
        spRef <- newSTRef (0 :: Int)
        let push v = do
              sp <- readSTRef spRef
              unsafeWrite stack sp v
              writeSTRef spRef (sp + 1)
        loop 0 dCount $ \v -> do
          c <- unsafeRead cnt v
          unsafeWrite deg v c >> unsafeWrite dead v 0 >> unsafeWrite jid v (-1)
          when (c <= 1 && not (isTerm v)) (push v)
        let peel = do
              sp <- readSTRef spRef
              when (sp > 0) $ do
                writeSTRef spRef (sp - 1)
                v <- unsafeRead stack (sp - 1)
                dv <- unsafeRead dead v
                when (dv == 0) $ do
                  unsafeWrite dead v 1
                  c <- unsafeRead cnt v
                  loop 0 c $ \k -> do
                    u <- unsafeRead nb (6 * v + k)
                    du <- unsafeRead dead u
                    when (du == 0) $ do
                      g <- unsafeRead deg u
                      unsafeWrite deg u (g - 1)
                      when (g - 1 <= 1 && not (isTerm u)) (push u)
                peel
        peel
        -- walk the chains outward from the doors (junctions numbered in order of discovery, chain interiors
        -- marked -2 so each chain is walked once, a direct junction-junction edge kept from its lower end)
        njR <- newSTRef (0 :: Int)
        neR <- newSTRef (0 :: Int)
        ntR <- newSTRef (0 :: Int)
        unsafeWrite stoff 0 0
        let addJ v t = do
              nj <- readSTRef njR
              unsafeWrite jid v nj >> unsafeWrite jnode nj v >> unsafeWrite compOf nj t
              writeSTRef njR (nj + 1)
              pure nj
            pushTerm x = do
              k <- readSTRef ntR
              unsafeWrite sterms k x
              writeSTRef ntR (k + 1)
            walk !prev !cur !inner = do
              jc <- unsafeRead jid cur
              dc <- unsafeRead deg cur
              if jc == -1 && dc == 2 && not (isTerm cur)
                then do
                  unsafeWrite jid cur (-2)
                  let pick !k = do
                        x <- unsafeRead nb (6 * cur + k)
                        dx <- unsafeRead dead x
                        if dx == 0 && x /= prev then pure k else pick (k + 1)
                  k <- pick 0
                  unsafeRead nt (6 * cur + k) >>= pushTerm
                  x <- unsafeRead nb (6 * cur + k)
                  walk cur x True
                else pure (cur, inner)
            process t !qi = do
              nj <- readSTRef njR
              when (qi < nj) $ do
                un <- unsafeRead jnode qi
                c <- unsafeRead cnt un
                loop 0 c $ \k0 -> do
                  cur <- unsafeRead nb (6 * un + k0)
                  dc <- unsafeRead dead cur
                  jc <- unsafeRead jid cur
                  unless (dc /= 0 || jc == -2) $ do
                    mark <- readSTRef ntR
                    unsafeRead nt (6 * un + k0) >>= pushTerm
                    (end, inner) <- walk un cur False
                    je <- unsafeRead jid end
                    jw <- if je < 0 then addJ end t else pure je
                    if jw /= qi && (inner || qi < jw)
                      then do
                        ne <- readSTRef neR
                        unsafeWrite seu ne qi >> unsafeWrite sev ne jw
                        readSTRef ntR >>= unsafeWrite stoff (ne + 1)
                        writeSTRef neR (ne + 1)
                      else writeSTRef ntR mark
                process t (qi + 1)
        forM_ [0 .. 3] $ \t -> do
          jt <- unsafeRead jid (termDp t)
          when (jt < 0) $ do
            j <- addJ (termDp t) t
            process t j
        nj <- readSTRef njR
        ne <- readSTRef neR
        ntc <- readSTRef ntR
        termL <- mapM (\t -> unsafeRead jid (termDp t)) [0 .. 3]
        compL <- mapM (unsafeRead compOf) termL
        let term = listArray (0, 3) termL :: UArray Int Int
            comp = listArray (0, 3) compL :: UArray Int Int
            outP = foldl (.|.) 0 [1 `shiftL` pairOf a b | a <- [0 .. 3], b <- [a + 1 .. 3], comp ! a == comp ! b]
        eu <- copyOut seu ne
        ev <- copyOut sev ne
        toff <- copyOut stoff (ne + 1)
        terms <- copyOut sterms ntc
        -- CSR adjacency
        aoffM <- newArray (0, nj) 0 :: ST s (STUArray s Int Int)
        loop 0 ne $ \e -> do
          let u = eu `unsafeAt` e
              v = ev `unsafeAt` e
          unsafeRead aoffM (u + 1) >>= unsafeWrite aoffM (u + 1) . (+ 1)
          unsafeRead aoffM (v + 1) >>= unsafeWrite aoffM (v + 1) . (+ 1)
        loop 0 nj $ \v -> do
          a <- unsafeRead aoffM v
          b <- unsafeRead aoffM (v + 1)
          unsafeWrite aoffM (v + 1) (a + b)
        fillM <- newArray (0, max 0 nj) 0 :: ST s (STUArray s Int Int)
        loop 0 nj $ \v -> unsafeRead aoffM v >>= unsafeWrite fillM v
        anbM <- newArray (0, max 1 (2 * ne) - 1) 0 :: ST s (STUArray s Int Int)
        aedM <- newArray (0, max 1 (2 * ne) - 1) 0 :: ST s (STUArray s Int Int)
        loop 0 ne $ \e -> do
          let u = eu `unsafeAt` e
              v = ev `unsafeAt` e
          fu <- unsafeRead fillM u
          unsafeWrite anbM fu v >> unsafeWrite aedM fu e >> unsafeWrite fillM u (fu + 1)
          fv <- unsafeRead fillM v
          unsafeWrite anbM fv u >> unsafeWrite aedM fv e >> unsafeWrite fillM v (fv + 1)
        aoff <- unsafeFreeze aoffM
        anb <- unsafeFreeze anbM
        aed <- unsafeFreeze aedM
        let dl = distinct A.! r
            gp = listArray (0, snd (bounds dl)) [pat `unsafeAt` (dl `unsafeAt` i) | i <- [0 .. snd (bounds dl)]]
        loop 0 3 $ \s -> unsafeWrite trees (3 * r + s) Nothing
        let g = Graph gp nj term comp outP ne eu ev toff terms aoff anb aed
        unsafeWrite graphs r (Just g)
        pure g

      -- Dijkstra over the contracted graph (weights in wArr), recording the shortest-path tree
      dijkstra g s total = do
        let j = gJ g
            e = gE g
            src = gTerm g `unsafeAt` s
            aoff = gAoff g
            anb = gAnb g
            aed = gAed g
            nbits = 64 - countLeadingZeros j
            mask = (1 `shiftL` nbits) - 1
        loop 0 j $ \i -> unsafeWrite dist i inf
        unsafeWrite dist src 0
        cntR <- newSTRef (0 :: Int)
        let visit v d pushF = do
              when (v /= src) $ do
                c <- readSTRef cntR
                unsafeWrite oV c v
                unsafeRead par v >>= unsafeWrite oP c
                unsafeRead ped v >>= unsafeWrite oE c
                writeSTRef cntR (c + 1)
              loop (aoff `unsafeAt` v) (aoff `unsafeAt` (v + 1)) $ \k -> do
                let u = anb `unsafeAt` k
                    ed = aed `unsafeAt` k
                we <- unsafeRead wArr ed
                du <- unsafeRead dist u
                let nd = d + we
                when (nd < du) $ do
                  unsafeWrite dist u nd >> unsafeWrite par u v >> unsafeWrite ped u ed
                  pushF nd u
        if total < 1 `shiftL` (62 - nbits)
          then do
            sizeR <- newSTRef (0 :: Int)
            let pushH d v = do
                  size <- readSTRef sizeR
                  writeSTRef sizeR (size + 1)
                  let key = (d `shiftL` nbits) .|. v
                      up !i
                        | i == 0 = unsafeWrite heap 0 key
                        | otherwise = do
                            let p = (i - 1) `shiftR` 1
                            hp <- unsafeRead heap p
                            if hp <= key then unsafeWrite heap i key else unsafeWrite heap i hp >> up p
                  up size
                popLoop = do
                  size <- readSTRef sizeR
                  when (size > 0) $ do
                    top <- unsafeRead heap 0
                    lastK <- unsafeRead heap (size - 1)
                    let sz = size - 1
                        down !i = do
                          let c = 2 * i + 1
                          if c >= sz
                            then unsafeWrite heap i lastK
                            else do
                              hc <- unsafeRead heap c
                              c' <-
                                if c + 1 < sz
                                  then do
                                    hc1 <- unsafeRead heap (c + 1)
                                    pure (if hc1 < hc then c + 1 else c)
                                  else pure c
                              hb <- unsafeRead heap c'
                              if hb >= lastK then unsafeWrite heap i lastK else unsafeWrite heap i hb >> down c'
                    writeSTRef sizeR sz
                    when (sz > 0) (down 0)
                    let v = top .&. mask
                        d = top `shiftR` nbits
                    dv <- unsafeRead dist v
                    when (d == dv) (visit v d pushH)
                    popLoop
            pushH 0 src
            popLoop
          else do
            setR <- newSTRef (Set.singleton (0, src))
            let pushS d v = modifySTRef' setR (Set.insert (d, v))
                popLoop = do
                  st <- readSTRef setR
                  case Set.minView st of
                    Nothing -> pure ()
                    Just ((d, v), rest) -> do
                      writeSTRef setR rest
                      dv <- unsafeRead dist v
                      when (d == dv) (visit v d pushS)
                      popLoop
            popLoop
        c <- readSTRef cntR
        loop 0 e $ \i -> unsafeWrite isTreeA i 0
        loop 0 c $ \i -> unsafeRead oE i >>= \ed -> unsafeWrite isTreeA ed 1
        nnR <- newSTRef (0 :: Int)
        loop 0 e $ \i -> do
          it <- unsafeRead isTreeA i
          du <- unsafeRead dist (gEu g `unsafeAt` i)
          when (it == 0 && du < inf) $ do
            k <- readSTRef nnR
            unsafeWrite oN k i
            writeSTRef nnR (k + 1)
        nnon <- readSTRef nnR
        tv <- copyOut oV c
        tp <- copyOut oP c
        te <- copyOut oE c
        tn <- copyOut oN nnon
        pure (Tree c tv tp te tn)

      -- distances from door s along the stored tree (into dist); False if the certificate fails
      evalTree g s (Tree c tv tp te tn) = do
        unsafeWrite dist (gTerm g `unsafeAt` s) 0
        loop 0 c $ \i -> do
          dp <- unsafeRead dist (tp `unsafeAt` i)
          we <- unsafeRead wArr (te `unsafeAt` i)
          unsafeWrite dist (tv `unsafeAt` i) (dp + we)
        let nnon = snd (bounds tn) + 1
            chk !i
              | i >= nnon = pure True
              | otherwise = do
                  let e = tn `unsafeAt` i
                  a <- unsafeRead dist (gEu g `unsafeAt` e)
                  b <- unsafeRead dist (gEv g `unsafeAt` e)
                  x <- unsafeRead wArr e
                  if a + x >= b && b + x >= a then chk (i + 1) else pure False
        chk 0

      expand r w1 pprev wb pb srcMask = do
        mg <- unsafeRead graphs r
        let dl = distinct A.! r
            same g = and [gPat g `unsafeAt` i == pprev `unsafeAt` (dl `unsafeAt` i) | i <- [0 .. snd (bounds dl)]]
        g <- case mg of
          Just g0 | same g0 -> pure g0
          _ -> build r pprev
        -- edge weights: gather (matrix entry + 1) of every hop, prefix-sum, difference per chain
        let terms = gTerms g
            toff = gToff g
            ntc = snd (bounds terms) + 1
        unsafeWrite pre 0 0
        let acc !k !s
              | k >= ntc = pure s
              | otherwise = do
                  let s' = s + w1 `unsafeAt` (terms `unsafeAt` k)
                  unsafeWrite pre (k + 1) s'
                  acc (k + 1) s'
        total <- acc 0 0
        loop 0 (gE g) $ \e -> do
          a <- unsafeRead pre (toff `unsafeAt` (e + 1))
          b <- unsafeRead pre (toff `unsafeAt` e)
          unsafeWrite wArr e (a - b)
        unsafeWrite pb r (gOut g)
        loop 0 6 $ \p -> unsafeWrite wb (6 * r + p) inf
        let comp = gComp g
        loop 0 3 $ \s -> do
          let targets = [t | t <- [s + 1 .. 3], comp `unsafeAt` t == comp `unsafeAt` s]
          when (testBit (srcMask :: Int) s && not (null targets)) $ do
            mt <- unsafeRead trees (3 * r + s)
            ok <- case mt of
              Just tr -> evalTree g s tr
              Nothing -> pure False
            unless ok $ dijkstra g s total >>= unsafeWrite trees (3 * r + s) . Just
            forM_ targets $ \t -> unsafeRead dist (gTerm g `unsafeAt` t) >>= unsafeWrite wb (6 * r + pairOf s t) . subtract 1

  -- which rooms are needed at which level
  let needs :: [UArray Int Bool] -- index 0 = level `levels`
      needs = iterate below top
        where
          top = accumArray (\_ v -> v) False (0, rc - 1) [(inRoot inp, True)]
          below cur = accumArray (\_ v -> v) False (0, rc - 1) [(dl `unsafeAt` i, True) | r <- [0 .. rc - 1], cur ! r, let dl = distinct A.! r, i <- [0 .. snd (bounds dl)]]
      needAt = A.listArray (0, levels) (reverse (take (levels + 1) needs)) :: Array Int (UArray Int Bool)
  wa0 <- newArray (0, 6 * rc - 1) inf :: ST s (STUArray s Int Int)
  pa0 <- newArray (0, rc - 1) 0 :: ST s (STUArray s Int Int)
  loop 0 rc $ \r -> when (needAt A.! 0 ! r) (mundane r wa0 pa0)
  let level k wa pa
        | k > levels = unsafeRead wa (6 * inRoot inp + 5)
        | otherwise = do
            waF <- unsafeFreeze wa :: ST s (UArray Int Int)
            paF <- unsafeFreeze pa :: ST s (UArray Int Int)
            let w1 = listArray (0, 6 * rc - 1) [x + 1 | x <- [waF `unsafeAt` i | i <- [0 .. 6 * rc - 1]]] :: UArray Int Int
                mask = if k == levels then 4 else 7 -- top level: only Left -> Right
            wb <- newArray (0, 6 * rc - 1) inf :: ST s (STUArray s Int Int)
            pb <- newArray (0, rc - 1) 0 :: ST s (STUArray s Int Int)
            loop 0 rc $ \r -> when (needAt A.! k ! r) (expand r w1 paF wb pb mask)
            level (k + 1) wb pb
  d <- level 1 wa0 pa0
  pure (if d < inf then d else -1)

-- | The baseline algorithm (Dijkstra over all 4n^2 (sub-block, side) nodes): reference for the tests and the
-- fallback for inputs with a walled-up doorway.
solveReference :: Input -> Int -> Int
solveReference inp ex
  | inRoot inp < 0 = -1
  | otherwise = let d = final ! (inRoot inp * 16 + 2 * 4 + 3) in if d < inf then d else -1
  where
    n = inN inp
    nn = n * n
    m = n `div` 2
    rc = inRooms inp
    doorCell = listArray (0, 3) [m, (n - 1) * n + m, m * n, m * n + n - 1] :: UArray Int Int
    entry = listArray (0, 3) [m * 4, ((n - 1) * n + m) * 4 + 1, m * n * 4 + 2, (m * n + n - 1) * 4 + 3] :: UArray Int Int
    level0 = listArray (0, rc * 16 - 1) [bfs r a ! (doorCell ! b) | r <- [0 .. rc - 1], a <- [0 .. 3], b <- [0 .. 3]] :: UArray Int Int
    bfs r a = runSTUArray $ do
      d <- newArray (0, nn - 1) inf
      unsafeWrite d (doorCell ! a) 0
      let go [] = pure ()
          go (v : rest) = do
            dv <- unsafeRead d v
            let (i, j) = v `divMod` n
            new <- fmap concat . mapM (\(y, x) -> do
                if y >= 0 && y < n && x >= 0 && x < n && inOpen inp ! (r * nn + y * n + x) == 1
                  then do
                    du <- unsafeRead d (y * n + x)
                    if du == inf then unsafeWrite d (y * n + x) (dv + 1) >> pure [y * n + x] else pure []
                  else pure []) $ [(i - 1, j), (i + 1, j), (i, j - 1), (i, j + 1)]
            go (rest ++ new)
      go [doorCell ! a]
      pure d
    final = iterate step level0 !! (ex + 1)
    step dist = listArray (0, rc * 16 - 1) [dij dist r a ! (entry ! b) | r <- [0 .. rc - 1], a <- [0 .. 3], b <- [0 .. 3]] :: UArray Int Int
    dij dist r a = runSTUArray $ do
      best <- newArray (0, 4 * nn - 1) inf
      unsafeWrite best (entry ! a) 0
      let go st = case Set.minView st of
            Nothing -> pure ()
            Just ((d, v), rest) -> do
              bv <- unsafeRead best v
              if d > bv
                then go rest
                else do
                  let (c, side) = v `divMod` 4
                      room = inNames inp ! (r * nn + c)
                      (i, j) = c `divMod` n
                      (di, dj, facing) = [(-1, 0, 1), (1, 0, 0), (0, -1, 3), (0, 1, 2)] !! side
                      inner = [(c * 4 + o, d + dist ! (room * 16 + side * 4 + o)) | o <- [0 .. 3], o /= side, dist ! (room * 16 + side * 4 + o) < inf]
                      outer = [((ni * n + nj) * 4 + facing, d + 1) | let ni = i + di, let nj = j + dj, ni >= 0, ni < n, nj >= 0, nj < n]
                  st' <- foldlM' rest (inner ++ outer) $ \acc (u, nd) -> do
                    bu <- unsafeRead best u
                    if nd < bu then unsafeWrite best u nd >> pure (Set.insert (nd, u) acc) else pure acc
                  go st'
      go (Set.singleton (0 :: Int, entry ! a))
      pure best
    foldlM' z xs f = foldr (\x k acc -> f acc x >>= k) pure xs z

part1 :: Input -> String
part1 inp = show (solve inp expansions)

-- | Day 12 has no second puzzle (the last star is awarded for all the others).
part2 :: Input -> String
part2 _ = show (0 :: Int)
