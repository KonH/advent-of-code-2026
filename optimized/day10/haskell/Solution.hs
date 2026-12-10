{-# LANGUAGE BangPatterns #-}
-- | Day 10 (optimized set): Icy Expanse – the Rust/C++ design in strict ST code.
--
-- * Parse: one flat grid per region with a wall border (stride = width + 2), unboxed 'UArray's for open tiles and
--   shelters, built with 'BS.unsafeIndex' loops.
-- * Part 1: every robot sits alone in its own walled-off maze, so the robot -> shelter assignment falls apart into one
--   choice per maze: a layered BFS to the nearest shelter that consumes the robot's component (validated; a region
--   where two robots share a component uses the general subset DP).
-- * Part 2: A* over the joint state packed into one 'Int' key with a bucket queue (LIFO inside a bucket, pathmax),
--   an 'IntMap' of best costs and stronger pair bounds than the baseline: exact pair distances from a layered reverse
--   BFS with one 'Word64' bit set per tile when one maze fits a 64-tile bounding box, otherwise (tree mazes with one
--   shelter) the shortest common supersequence of the two robots' remaining paths from a bit-parallel LCS. Only the
--   16 pairs with the largest bound at the start are kept.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input, Region, parse, part1, part2, regionCost, broadcastCost) where

import Control.DeepSeq (NFData (..))
import Control.Monad (forM_, when)
import Control.Monad.ST (ST, runST)
import Data.Array.Base (unsafeAt, unsafeRead, unsafeWrite)
import Data.Array.ST (STUArray, newArray, runSTUArray)
import Data.Array.Unboxed (UArray, listArray, bounds)
import Data.Bits (complement, countLeadingZeros, countTrailingZeros, popCount, shiftL, shiftR, xor, (.&.), (.|.))
import qualified Data.ByteString.Char8 as BS
import qualified Data.ByteString.Unsafe as BU
import qualified Data.IntMap.Strict as IM
import qualified Data.Map.Strict as M
import Data.List (foldl', sortOn)
import Data.Word (Word64, Word8)

data Region = Region
  { rStride :: !Int
  , rOpen :: !(UArray Int Word8)
  , rShelter :: !(UArray Int Word8)
  , rRobots :: ![Int]
  }

instance NFData Region where
  rnf (Region _ _ _ rs) = rnf rs

type Input = [Region]

-- ------------------------------------------------------------------------------------------ parse

parse :: BS.ByteString -> Input
parse = go [] . BS.lines . BS.filter (/= '\r')
  where
    go acc [] = region acc
    go acc (l : ls)
      | BS.null (BS.strip l) = region acc ++ go [] ls
      | otherwise = go (l : acc) ls
    region [] = []
    region rev = [mkRegion (reverse rev)]

mkRegion :: [BS.ByteString] -> Region
mkRegion rows = Region stride open shel robots
  where
    width = maximum (map BS.length rows)
    stride = width + 2
    n = stride * (length rows + 2)
    cells = [((y + 1) * stride + 1 + x, BU.unsafeIndex row x) | (y, row) <- zip [0 ..] rows, x <- [0 .. BS.length row - 1]]
    fill :: (Word8 -> Word8) -> UArray Int Word8
    fill f = runSTUArray $ do
      a <- newArray (0, n - 1) 0
      forM_ cells $ \(i, ch) -> unsafeWrite a i (f ch)
      pure a
    open = fill (\ch -> if ch /= 35 then 1 else 0)
    shel = fill (\ch -> if ch == 83 then 1 else 0)
    robots = [i | (i, ch) <- cells, ch == 64]

deltas :: Int -> [Int]
deltas s = [-s, s, -1, 1]

-- ------------------------------------------------------------------------------------------ part 1

-- | General path: BFS distances of every robot and the minimum assignment over subsets of shelters.
regionCostGeneric :: Region -> Int
regionCostGeneric (Region s open shel robots) = minimum [v | (m, v) <- IM.toList best, popCount m == k]
  where
    n = snd (bounds open) + 1
    shelters = [i | i <- [0 .. n - 1], shel `unsafeAt` i /= 0]
    k = length robots
    cost = [[IM.findWithDefault (-1) t d | t <- shelters] | r <- robots, let d = bfs r]
    bfs r = walk (IM.singleton r 0) [r] []
      where
        walk dist [] [] = dist
        walk dist [] nxt = walk dist (reverse nxt) []
        walk dist (c : cs) nxt =
          let dc = dist IM.! c
              nbs = [nb | dl <- deltas s, let nb = c + dl, open `unsafeAt` nb /= 0, not (IM.member nb dist)]
              dist' = foldl' (\m nb -> IM.insert nb (dc + 1) m) dist nbs
           in walk dist' cs (reverse nbs ++ nxt)
    best = foldl' step (IM.singleton 0 0) [0 .. (1 `shiftL` length shelters) - 1 :: Int]
    step b m = case IM.lookup m b of
      Just v | popCount m < k ->
        let row = cost !! popCount m
         in foldl' (\acc (j, c) -> if c >= 0 && m .&. (1 `shiftL` j) == 0
                                     then IM.insertWith min (m .|. (1 `shiftL` j)) (v + c) acc else acc) b (zip [0 ..] row)
      _ -> b

-- | Fast path: one layered BFS per robot (walls pre-marked as seen); a robot found already seen shares its component
-- with an earlier robot and sends the region to the general path.
regionCost :: Region -> Int
regionCost reg@(Region s open shel robots) = maybe (regionCostGeneric reg) id $ runST $ do
  let n = snd (bounds open) + 1
  seen <- newArray (0, n - 1) 0 :: ST st (STUArray st Int Word8)
  forM_ [0 .. n - 1] $ \i -> unsafeWrite seen i (open `unsafeAt` i `xor` 1)
  queue <- newArray (0, n + 4) 0 :: ST st (STUArray st Int Int)
  let robot [] !total = pure (Just total)
      robot (r : rs) !total = do
        sr <- unsafeRead seen r
        if sr /= 0 then pure Nothing else do
          unsafeWrite seen r 1
          unsafeWrite queue 0 r
          near <- layer 0 1 0 (-1)
          if near < 0 then pure Nothing else robot rs (total + near)
      -- one BFS layer [h, end) at the given depth
      layer !h !t !depth !near
        | h >= t = pure near
        | otherwise = do
            (t', near') <- scan h t t depth near
            layer t t' (depth + 1) near'
      scan !h !end !t !depth !near
        | h >= end = pure (t, near)
        | otherwise = do
            c <- unsafeRead queue h
            let near' = if near < 0 && shel `unsafeAt` c /= 0 then depth else near
            t1 <- push t (c - s)
            t2 <- push t1 (c + s)
            t3 <- push t2 (c - 1)
            t4 <- push t3 (c + 1)
            scan (h + 1) end t4 depth near'
      push !t nb = do
        v <- unsafeRead seen nb
        if v /= 0 then pure t else unsafeWrite seen nb 1 >> unsafeWrite queue t nb >> pure (t + 1)
  robot robots 0

part1 :: Input -> String
part1 = show . product . map regionCost

-- ------------------------------------------------------------------------------------------ mazes

data Maze = Maze
  { mN :: !Int
  , mStart :: !Int
  , mMv :: !(UArray Int Int) -- mv[x * 4 + d]; tiles numbered in BFS order from the shelters (parents first)
  , mD1 :: !(UArray Int Int) -- distance to the nearest shelter
  , mBoxOk :: !Bool
  , mBit :: !(UArray Int Int)
  , mCells :: !Word64
  , mGoals :: !Word64
  , mCan :: ![Word64]
  , mDelta :: ![Int]
  , mScsOk :: !Bool
  , mRev :: !(UArray Int Int) -- reversed path string of the start tile (directions 0..3)
  , mJLen :: !(UArray Int Int) -- distance to the shelter from the tile where x's path joins the start path
  }

-- | Mazes of all robots; Nothing if two robots share a component.
buildMazes :: Region -> Maybe [Maze]
buildMazes (Region s open shel robots) = runST $ do
  let n = snd (bounds open) + 1
      ds = deltas s
      isOpen i = open `unsafeAt` i /= 0
  owner <- newArray (0, n - 1) False :: ST st (STUArray st Int Bool)
  loc <- newArray (0, n - 1) (-1) :: ST st (STUArray st Int Int)
  let flood [] acc = pure (reverse acc)
      flood (c : cs) acc = do
        nbs <- fmap concat $ mapM (\d -> let nb = c + d in
                 if not (isOpen nb) then pure [] else do
                   o <- unsafeRead owner nb
                   if o then pure [] else unsafeWrite owner nb True >> pure [nb]) ds
        flood (cs ++ nbs) (c : acc)
      oneMaze robot = do
        comp <- flood [robot] []
        let nTiles = length comp
            edges2 = sum [1 | c <- comp, d <- ds, isOpen (c + d)] :: Int
            goals = filter (\c -> shel `unsafeAt` c /= 0) comp
        when (null goals) $ error "a robot cannot reach any shelter"
        -- BFS from the shelters: order, d1, parent, direction to the parent
        forM_ (zip [0 ..] goals) $ \(i, c) -> unsafeWrite loc c i
        let bfs [] _ acc = pure acc
            bfs ((c, h, dc) : q) next acc = do
              new <- fmap concat $ mapM (\d -> let nb = c + (ds !! d) in
                       if not (isOpen nb) then pure [] else do
                         l <- unsafeRead loc nb
                         if l >= 0 then pure [] else pure [(nb, d)]) [0 .. 3]
              -- assign indices in order
              let assign [] nx out = pure (nx, out)
                  assign ((nb, d) : rest) nx out = do
                    l <- unsafeRead loc nb
                    if l >= 0 then assign rest nx out else do
                      unsafeWrite loc nb nx
                      assign rest (nx + 1) ((nb, nx, dc + 1, h, d `xor` 1) : out)
              (next', added) <- assign new next []
              let added' = reverse added
              bfs (q ++ [(nb, ix, d) | (nb, ix, d, _, _) <- added']) next' (acc ++ [(nb, d, p, pd) | (nb, _, d, p, pd) <- added'])
        let g0 = [(c, i, 0) | (i, c) <- zip [0 ..] goals]
        rest <- bfs g0 (length goals) []
        let orderL = goals ++ [c | (c, _, _, _) <- rest]
            d1L = map (const 0) goals ++ [d | (_, d, _, _) <- rest]
            parL = map (const (-1)) goals ++ [p | (_, _, p, _) <- rest]
            pdL = map (const 0) goals ++ [pd | (_, _, _, pd) <- rest]
            arr :: [Int] -> UArray Int Int
            arr xs = listArray (0, length xs - 1) xs
            d1 = arr d1L
            par = arr parL
            pdir = arr pdL
        start <- unsafeRead loc robot
        mvL <- sequence [ if isOpen (c + d) then unsafeRead loc (c + d) else pure x
                        | (x, c) <- zip [0 ..] orderL, d <- ds ]
        let mv = arr mvL
            rowsC = map (`div` s) orderL
            colsC = map (`mod` s) orderL
            (minR, minC) = (minimum rowsC, minimum colsC)
            bw = maximum colsC - minC + 1
            bh = maximum rowsC - minR + 1
            boxOk = nTiles <= 64 && bw * bh <= 64
            bitL = [(r - minR) * bw + c - minC | (r, c) <- zip rowsC colsC]
            bitOf b = 1 `shiftL` b :: Word64
            cellsW = foldl' (.|.) 0 (map bitOf bitL)
            goalsW = foldl' (.|.) 0 [bitOf b | (b, dd) <- zip bitL d1L, dd == 0]
            canW = [foldl' (.|.) 0 [bitOf b | (x, b) <- zip [0 ..] bitL, mv `unsafeAt` (x * 4 + d) /= x] | d <- [0 .. 3]]
            scsOk = length goals == 1 && edges2 `div` 2 + 1 == nTiles
            pathTiles = takeWhile (>= 0) (iterate (par `unsafeAt`) start)
            revA = runSTUArray $ do
              a <- newArray (0, max 0 (d1 `unsafeAt` start) - 1) 0
              forM_ pathTiles $ \c -> let dc = d1 `unsafeAt` c in when (dc > 0) $ unsafeWrite a (dc - 1) (pdir `unsafeAt` c)
              pure a
            jlenA = runSTUArray $ do
              onPath <- newArray (0, nTiles - 1) False :: ST s2 (STUArray s2 Int Bool)
              forM_ pathTiles $ \c -> unsafeWrite onPath c True
              a <- newArray (0, nTiles - 1) 0
              forM_ [0 .. nTiles - 1] $ \x -> do
                p <- unsafeRead onPath x
                v <- if p then pure (d1 `unsafeAt` x) else unsafeRead a (par `unsafeAt` x)
                unsafeWrite a x v
              pure a
        forM_ orderL $ \c -> unsafeWrite loc c (-1)
        pure Maze { mN = nTiles, mStart = start, mMv = mv, mD1 = d1, mBoxOk = boxOk, mBit = arr bitL
                  , mCells = cellsW, mGoals = goalsW, mCan = canW, mDelta = [-bw, bw, -1, 1], mScsOk = scsOk
                  , mRev = if scsOk then revA else arr [], mJLen = if scsOk then jlenA else arr [] }
      go [] acc = pure (Just (reverse acc))
      go (r : rs) acc = do
        o <- unsafeRead owner r
        if o then pure Nothing else do
          unsafeWrite owner r True
          m <- oneMaze r
          go rs (m : acc)
  go robots []

-- ------------------------------------------------------------------------------------------ pair bounds

-- | Exact pair distances, table[x * 64 + bit b y] (-1 = never), by a layered reverse BFS with one Word64 of b
-- positions per a tile (a predecessor step is a shift plus two masks).
exactPair :: Maze -> Maze -> UArray Int Int
exactPair a b = runSTUArray $ do
  let na = mN a
      mv = mMv a
      stay = map (\c -> mCells b .&. complement c) (mCan b)
      dirs = zip4' [0 ..] (mDelta b) (mCan b) stay
  dist <- newArray (0, na * 64 - 1) (-1)
  seen <- newArray (0, na - 1) 0 :: ST s (STUArray s Int Word64)
  f0 <- newArray (0, na - 1) 0 :: ST s (STUArray s Int Word64)
  n0 <- newArray (0, na - 1) 0 :: ST s (STUArray s Int Word64)
  forM_ [0 .. na - 1] $ \x -> when (mD1 a `unsafeAt` x == 0) $ unsafeWrite seen x (mGoals b) >> unsafeWrite f0 x (mGoals b)
  let loop !level front next = do
        forM_ [0 .. na - 1] $ \x -> do
          let bitsOf 0 = pure ()
              bitsOf m = unsafeWrite dist (x * 64 + countTrailingZeros m) level >> bitsOf (m .&. (m - 1))
          unsafeRead front x >>= bitsOf
        forM_ [0 .. na - 1] $ \x -> unsafeWrite next x 0
        forM_ dirs $ \(d, sh, can, st) ->
          forM_ [0 .. na - 1] $ \px -> do
            m <- unsafeRead front (mv `unsafeAt` (px * 4 + d))
            let moved = if sh > 0 then m `shiftR` sh else m `shiftL` negate sh
            o <- unsafeRead next px
            unsafeWrite next px (o .|. (moved .&. can) .|. (m .&. st))
        let fold !x !anyNew
              | x >= na = pure anyNew
              | otherwise = do
                  v <- unsafeRead next x
                  sv <- unsafeRead seen x
                  let nv = v .&. complement sv
                  unsafeWrite next x nv
                  unsafeWrite seen x (sv .|. nv)
                  fold (x + 1) (anyNew .|. nv)
        anyNew <- fold 0 0
        if anyNew == 0 then pure dist else loop (level + 1) next front
  loop 0 f0 n0
  where
    zip4' (w : ws) (x : xs) (y : ys) (z : zs) = (w, x, y, z) : zip4' ws xs ys zs
    zip4' _ _ _ _ = []

-- | Bit-parallel LCS (Allison-Dix) of b's reversed path against every prefix of a's: (words, rows, zeros) where
-- zeros[t * (w + 1) + k] counts zero bits of row t below word k, so lcs t len = zero bits of row t below bit len.
data Scs = Scs !Int !(UArray Int Word64) !(UArray Int Int)

pathScs :: Maze -> Maze -> Scs
pathScs a b = Scs w rows zeros
  where
    nbRev = snd (bounds (mRev b)) + 1
    naRev = snd (bounds (mRev a)) + 1
    w = nbRev `div` 64 + 1
    matches = runSTUArray $ do
      m <- newArray (0, 4 * w - 1) 0
      forM_ [0 .. nbRev - 1] $ \j -> do
        let i = (mRev b `unsafeAt` j) * w + j `shiftR` 6
        o <- unsafeRead m i
        unsafeWrite m i (o .|. (1 `shiftL` (j .&. 63)))
      pure m
    rows = runSTUArray $ do
      r <- newArray (0, (naRev + 1) * w - 1) maxBound
      forM_ [1 .. naRev] $ \t -> do
        let mt = (mRev a `unsafeAt` (t - 1)) * w
            go !k !carry = when (k < w) $ do
              p <- unsafeRead r ((t - 1) * w + k)
              let u = p .&. (matches `unsafeAt` (mt + k))
                  s1 = p + u
                  c1 = if s1 < p then 1 else 0
                  s2 = s1 + carry
                  c2 = if s2 < s1 then 1 else 0
              unsafeWrite r (t * w + k) (s2 .|. (p .&. complement u))
              go (k + 1) (c1 .|. c2 :: Word64)
        go 0 0
      pure r
    zeros = runSTUArray $ do
      z <- newArray (0, (naRev + 1) * (w + 1) - 1) 0
      forM_ [0 .. naRev] $ \t -> forM_ [0 .. w - 1] $ \k -> do
        o <- unsafeRead z (t * (w + 1) + k)
        unsafeWrite z (t * (w + 1) + k + 1) (o + popCount (complement (rows `unsafeAt` (t * w + k))))
      pure z

lcs :: Scs -> Int -> Int -> Int
lcs (Scs w rows zeros) t len
  | rem' == 0 = base
  | otherwise = base + popCount (complement (rows `unsafeAt` (t * w + k)) .&. ((1 `shiftL` rem') - 1))
  where
    k = len `shiftR` 6
    rem' = len .&. 63
    base = zeros `unsafeAt` (t * (w + 1) + k)

data Bound = Exact !(UArray Int Int) | ScsB !Scs

data Pair = Pair !Int !Int !Bound

-- ------------------------------------------------------------------------------------------ A*

-- | Fewest broadcast instructions after which every robot of the region sits in a shelter.
broadcastCost :: Region -> Int
broadcastCost reg = case buildMazes reg of
  Nothing -> error "two robots share one maze"
  Just [] -> 0
  Just msL
    | bitsTotal > 64 -> genericCost ms
    | h0 < 0 -> error "the robots can never all be in shelters at once"
    | otherwise -> search (IM.singleton 0 [(startKey, 0)]) (IM.singleton startKey 0)
    where
      ms = listArray' msL
      k = length msL
      widths = [max 1 (64 - countLeadingZeros (mN m - 1)) | m <- msL]
      shifts = listArrayI (scanl (+) 0 widths)
      fields = listArrayI [(1 `shiftL` wd) - 1 | wd <- widths]
      bitsTotal = sum widths
      maze i = ms !!! i
      allPairs =
        [ p | i <- [0 .. k - 1], j <- [i + 1 .. k - 1], let (mi, mj) = (maze i, maze j)
        , Just p <- [ if mBoxOk mi || mBoxOk mj
                        then let (a, b) = if not (mBoxOk mj) || (mBoxOk mi && mN mi > mN mj) then (j, i) else (i, j)
                              in Just (Pair a b (Exact (exactPair (maze a) (maze b))))
                        else if mScsOk mi && mScsOk mj then Just (Pair i j (ScsB (pathScs mi mj))) else Nothing ] ]
      pairBound (Pair i j bnd) x y = case bnd of
        Exact t -> t `unsafeAt` (x * 64 + mBit (maze j) `unsafeAt` y)
        ScsB sc ->
          let (a, b) = (maze i, maze j)
              la = mJLen a `unsafeAt` x
              lb = mJLen b `unsafeAt` y
           in maximum [la + lb - lcs sc la lb, mD1 a `unsafeAt` x, mD1 b `unsafeAt` y]
      starts = [mStart m | m <- msL]
      startArr = listArrayI starts
      pairs
        | length allPairs > maxPairs =
            map snd . take maxPairs . sortOn fst $
              [((negate (pairBound p (startArr `unsafeAt` i) (startArr `unsafeAt` j)), q), p)
              | (q, p@(Pair i j _)) <- zip [0 :: Int ..] allPairs]
        | otherwise = allPairs
      covered = IM.fromList [(c, ()) | Pair i j _ <- pairs, c <- [i, j]]
      singles = [i | i <- [0 .. k - 1], not (IM.member i covered)]
      posOf key i = (key `shiftR'` (shifts `unsafeAt` i)) .&. (fields `unsafeAt` i)
      h key = goP pairs singlesBest
        where
          singlesBest = foldl' (\b i -> max b (mD1 (maze i) `unsafeAt` posOf key i)) 0 singles
          goP [] !b = b
          goP (p@(Pair i j _) : ps) !b =
            let v = pairBound p (posOf key i) (posOf key j) in if v < 0 then -1 else goP ps (max b v)
      startKey = foldl' (\acc i -> acc .|. ((startArr `unsafeAt` i) `shiftL` (shifts `unsafeAt` i))) 0 [0 .. k - 1]
      h0 = h startKey
      done key = all (\i -> mD1 (maze i) `unsafeAt` posOf key i == 0) [0 .. k - 1]
      child key d = foldl' (\acc i -> acc .|. ((mMv (maze i) `unsafeAt` (posOf key i * 4 + d)) `shiftL` (shifts `unsafeAt` i))) 0 [0 .. k - 1]
      -- bucket queue over f - h0 (LIFO inside a bucket); children never go below the parent's bucket (pathmax)
      search buckets best = case IM.minViewWithKey buckets of
        Nothing -> error "the robots can never all be in shelters at once"
        Just ((f, items), rest) -> bucket f items rest best
      bucket _ [] rest best = search rest best
      bucket f ((key, g) : more) rest best
        | IM.findWithDefault maxBound key best < g = bucket f more rest best
        | done key = g
        | otherwise =
            let g1 = g + 1
                expand (!cur, !bk, !bs) d =
                  let nk = child key d
                   in case IM.lookup nk bs of
                        Just old | old <= g1 -> (cur, bk, bs)
                        _ ->
                          let hv = h nk
                           in if hv < 0 then (cur, bk, bs) else
                                let fb = max f (g1 + hv - h0)
                                    bs' = IM.insert nk g1 bs
                                 in if fb == f then ((nk, g1) : cur, bk, bs')
                                    else (cur, IM.insertWith (++) fb [(nk, g1)] bk, bs')
                (cur', rest', best') = foldl' expand (more, rest, best) [0 .. 3]
             in bucket f cur' rest' best'

maxPairs :: Int
maxPairs = 16

shiftR' :: Int -> Int -> Int
shiftR' x n = fromIntegral ((fromIntegral x :: Word64) `shiftR` n)

listArrayI :: [Int] -> UArray Int Int
listArrayI xs = listArray (0, length xs - 1) xs

newtype Boxed a = Boxed (IM.IntMap a)

listArray' :: [a] -> Boxed a
listArray' = Boxed . IM.fromList . zip [0 ..]

(!!!) :: Boxed a -> Int -> a
Boxed m !!! i = m IM.! i

-- | General path (more than 64 key bits): list states, single-robot bound.
genericCost :: Boxed Maze -> Int
genericCost (Boxed mm) = go (IM.singleton (hS start) [(start, 0)]) (M.singleton start 0)
  where
    msL = IM.elems mm
    start = map mStart msL
    hS s = maximum (0 : zipWith (\m p -> mD1 m `unsafeAt` p) msL s)
    go buckets best = case IM.minViewWithKey buckets of
      Nothing -> error "the robots can never all be in shelters at once"
      Just ((_, []), rest) -> go rest best
      Just ((f, (s, g) : more), rest)
        | M.findWithDefault maxBound s best < g -> go (IM.insert f more rest) best
        | hS s == 0 -> g
        | otherwise ->
            let cands = [n | d <- [0 .. 3], let n = zipWith (\m p -> mMv m `unsafeAt` (p * 4 + d)) msL s, M.findWithDefault maxBound n best > g + 1]
                best' = foldl' (\b n -> M.insert n (g + 1) b) best cands
                bk = foldl' (\b n -> IM.insertWith (++) (g + 1 + hS n) [(n, g + 1)] b) (IM.insert f more rest) cands
             in go bk best'

part2 :: Input -> String
part2 = show . product . map broadcastCost
