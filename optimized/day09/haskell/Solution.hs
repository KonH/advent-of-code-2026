{-# LANGUAGE BangPatterns #-}
-- | Day 9 (optimized set): the C++ design in strict 'ST' code over unboxed arrays.
--
-- * One byte per tile: connected sides in bits 0-3, blocked sides in bits 4-7 (obstructions and the border 0xFF);
--   the degree rule is a 256-entry table, a side is always written on both tiles at once.
-- * The local rules run as a work-list (push a tile whenever its action becomes non-zero).
-- * Part 2 adds the path-end rule: when two ends of one partial path are neighbours and the path does not yet hold
--   every tile, the side between them is blocked. With it the propagation decides the whole loop on my input; a
--   depth-first search (restoring array snapshots on failure) remains as the fallback.
module Solution (Input, parse, part1, part2) where

import Control.DeepSeq (NFData (..))
import Control.Monad (forM_, when)
import Control.Monad.ST (ST, runST)
import Data.Array.Base (unsafeAt, unsafeRead, unsafeWrite)
import Data.Array.ST (STUArray, newArray, newArray_, runSTUArray)
import Data.Array.Unboxed (UArray, listArray)
import Data.Bits (complement, countTrailingZeros, popCount, shiftL, shiftR, testBit, xor, (.&.), (.|.))
import qualified Data.ByteString as B
import qualified Data.ByteString.Unsafe as BU
import Data.Word (Word8)

-- | Grid with a one-tile obstruction border, flat row-major (stride = width + 2). code: 0x80 obstruction,
-- 0 damaged, otherwise the port mask (bit 0 N, 1 E, 2 S, 3 W).
data Input = Input {height :: !Int, width :: !Int, stride :: !Int, cells :: !Int, code :: !(UArray Int Word8)}

instance NFData Input where
  rnf (Input _ _ _ _ c) = c `seq` ()

obst :: Word8
obst = 0x80

codeOf :: UArray Int Word8
codeOf = listArray (0, 255) [c (toEnum i) | i <- [0 .. 255 :: Int]]
  where
    c ch = case ch of
      '#' -> obst
      '|' -> 0x5
      '-' -> 0xA
      'F' -> 0x6
      '7' -> 0xC
      'L' -> 0x3
      'J' -> 0x9
      _ -> 0

contra :: Int
contra = 0x100

-- | Degree rule: contra, or sides to connect | sides to block << 4.
actT :: UArray Int Int
actT = listArray (0, 255) (map rule [0 .. 255])
  where
    rule s
      | s == 0xFF = 0
      | y .&. m /= 0 || py > 2 || py + pf < 2 = contra
      | py == 2 && f /= 0 = f `shiftL` 4
      | py + pf == 2 && f /= 0 = f
      | otherwise = 0
      where
        y = s .&. 15
        m = s `shiftR` 4
        f = 15 .&. complement (y .|. m)
        py = popCount y
        pf = popCount f

-- | Cost of a tile state when all four sides are decided, else 0.
decidedCost :: UArray Int Int
decidedCost = listArray (0, 255) [if (s .|. s `shiftR` 4) .&. 15 == 15 then cost (s .&. 15) else 0 | s <- [0 .. 255 :: Int]]
  where
    cost m = case m of
      0x5 -> 2
      0xA -> 3
      0x6 -> 5
      0xC -> 7
      0x3 -> 11
      0x9 -> 13
      _ -> 0

-- | What a neighbour with code q gives the facing side d of a damaged tile (index d * 256 + q).
facingT :: UArray Int Word8
facingT = listArray (0, 1023) [f d q | d <- [0 .. 3 :: Int], q <- [0 .. 255 :: Int]]
  where
    f d q
      | q == 0x80 = 16 `shiftL` d
      | q > 0 && q < 16 = if testBit q (d `xor` 2) then 1 `shiftL` d else 16 `shiftL` d
      | otherwise = 0

parse :: B.ByteString -> Input
parse bs = Input h w st n arr
  where
    rows = filter (not . B.null) [B.dropWhileEnd isSp (B.dropWhile isSp l) | l <- B.split 10 bs]
    isSp c = c == 13 || c == 32
    h = length rows
    w = maximum (0 : map B.length rows)
    st = w + 2
    n = st * (h + 2)
    arr = runSTUArray $ do
      a <- newArray (0, n - 1) obst
      forM_ (zip [1 ..] rows) $ \(r, row) ->
        let base = r * st + 1
            go !c
              | c >= B.length row = pure ()
              | otherwise = unsafeWrite a (base + c) (codeOf `unsafeAt` fromIntegral (BU.unsafeIndex row c)) >> go (c + 1)
         in go 0
      pure a

type Arr8 s = STUArray s Int Word8

type ArrI s = STUArray s Int Int

offset :: Int -> Int -> Int
offset s d = case d of
  0 -> negate s
  1 -> 1
  2 -> s
  _ -> -1
{-# INLINE offset #-}

loopFromTo :: Int -> Int -> (Int -> ST s ()) -> ST s ()
loopFromTo !lo !hi f = go lo
  where
    go !i
      | i >= hi = pure ()
      | otherwise = f i >> go (i + 1)
{-# INLINE loopFromTo #-}

-- | Initial side masks from the given pieces, obstructions and given neighbours (borders are 0xFF).
initialState :: Input -> ST s (Arr8 s)
initialState (Input _ _ s n c) = do
  st <- newArray (0, n - 1) 0xFF
  loopFromTo s (n - s) $ \i -> do
    let k = c `unsafeAt` i
        fc d q = facingT `unsafeAt` (d * 256 + fromIntegral q)
        v
          | k == obst = 0xFF
          | k == 0 =
              fc 0 (c `unsafeAt` (i - s)) .|. fc 1 (c `unsafeAt` (i + 1))
                .|. fc 2 (c `unsafeAt` (i + s)) .|. fc 3 (c `unsafeAt` (i - 1))
          | otherwise = k .|. ((complement k .&. 15) `shiftL` 4)
    unsafeWrite st i v
  pure st

act :: Word8 -> Int
act v = actT `unsafeAt` fromIntegral v
{-# INLINE act #-}

-- | Local rules until nothing changes: a work-list of tiles whose action is non-zero.
localFixpoint :: Input -> Arr8 s -> ST s ()
localFixpoint (Input _ _ s n _) st = do
  stack <- newArray_ (0, n) :: ST s (ArrI s)
  queued <- newArray (0, n - 1) 0 :: ST s (Arr8 s)
  let seed !i !top
        | i >= n - s = pure top
        | otherwise = do
            v <- unsafeRead st i
            if act v /= 0 && act v /= contra
              then unsafeWrite stack top i >> unsafeWrite queued i 1 >> seed (i + 1) (top + 1)
              else seed (i + 1) top
      run !top
        | top == 0 = pure ()
        | otherwise = do
            let top' = top - 1
            i <- unsafeRead stack top'
            unsafeWrite queued i 0
            v <- unsafeRead st i
            let a = act v
            if a == 0 || a == contra
              then run top'
              else do
                unsafeWrite st i (v .|. fromIntegral a)
                let side !d !t
                      | d == 4 = pure t
                      | not (testBit a d) && not (testBit a (d + 4)) = side (d + 1) t
                      | otherwise = do
                          let j = i + offset s d
                              o = d `xor` 2
                              bitv = if testBit a d then 1 `shiftL` o else 16 `shiftL` o
                          vj <- unsafeRead st j
                          let vj' = vj .|. bitv
                          unsafeWrite st j vj'
                          q <- unsafeRead queued j
                          let aj = act vj'
                          if q == 0 && aj /= 0 && aj /= contra
                            then unsafeWrite stack t j >> unsafeWrite queued j 1 >> side (d + 1) (t + 1)
                            else side (d + 1) t
                t2 <- side 0 top'
                run t2
  seed s 0 >>= run

-- | Σ cost × (1 + row + 1000 × column) over the decided tiles.
boardCost :: Input -> Arr8 s -> ST s Int
boardCost (Input h w s _ _) st = rows 0 0
  where
    rows !r !acc
      | r >= h = pure acc
      | otherwise = do
          let base = (r + 1) * s + 1
              cols !c !s1 !s2
                | c >= w = pure (acc + (1 + r) * s1 + 1000 * s2)
                | otherwise = do
                    v <- unsafeRead st (base + c)
                    let x = decidedCost `unsafeAt` fromIntegral v
                    cols (c + 1) (s1 + x) (s2 + x * c)
          acc' <- cols 0 0 0
          rows (r + 1) acc'

part1 :: Input -> String
part1 inp = show $ runST $ do
  st <- initialState inp
  localFixpoint inp st
  boardCost inp st

-- ---------- Part 2 ----------

data L s = L
  { lSt :: !(Arr8 s)
  , lEnd, lLen :: !(ArrI s) -- partner end / path length, meaningful at path ends only
  , lStack :: !(ArrI s)
  , lQueued :: !(Arr8 s)
  , lTop :: !(ArrI s) -- one cell: stack height
  , lTiles :: !Int
  }

pop4 :: Word8 -> Int
pop4 v = popCount (v .&. 15)
{-# INLINE pop4 #-}

part2 :: Input -> String
part2 inp@(Input _ _ s n _) = show $ runST $ do
  st <- initialState inp
  localFixpoint inp st
  -- validity, tile counts and the path ends (tiles with exactly one connection)
  let scan !i !bad !tiles !conn ends
        | i < s = pure (bad, tiles, conn, ends)
        | otherwise = do
            v <- unsafeRead st i
            let isTile = v /= 0xFF
                p = pop4 v
            scan (i - 1) (bad || act v == contra) (tiles + fromEnum isTile) (conn + fromEnum (isTile && p > 0))
              (if isTile && p == 1 then i : ends else ends)
  (bad, tiles, conn, ends) <- scan (n - s - 1) False 0 0 []
  if bad
    then pure 0
    else do
      endA <- newArray_ (0, n - 1)
      lenA <- newArray_ (0, n - 1)
      done <- newArray (0, n - 1) 0 :: ST s (Arr8 s)
      stack <- newArray_ (0, n)
      queued <- newArray (0, n - 1) 0
      topA <- newArray (0, 0) 0
      let l = L st endA lenA stack queued topA tiles
      -- walk every path of known connections from one end to the other
      let walk !cur !came !len = do
            v <- unsafeRead st cur
            let rest = (v .&. 15) .&. complement came
            if rest == 0
              then pure (cur, len)
              else do
                let d = countTrailingZeros rest
                walk (cur + offset s d) (1 `shiftL` (d `xor` 2)) (len + 1)
      forM_ ends $ \e -> do
        dn <- unsafeRead done e
        when (dn == 0) $ do
          v <- unsafeRead st e
          let d = countTrailingZeros (v .&. 15)
          (f, len) <- walk (e + offset s d) (1 `shiftL` (d `xor` 2)) 2
          unsafeWrite done e 1 >> unsafeWrite done f 1
          unsafeWrite endA e f >> unsafeWrite endA f e
          unsafeWrite lenA e len >> unsafeWrite lenA f len
      covered <- sumM ends $ \e -> do
        f <- unsafeRead endA e
        if f > e then unsafeRead lenA e else pure 0
      if covered /= conn
        then closedLoop inp st tiles conn
        else do
          -- path-end rule for the paths found
          let rule [] = pure True
              rule (i : rest) = do
                f <- unsafeRead endA i
                len <- unsafeRead lenA i
                v <- unsafeRead st i
                let d
                      | f - i == 1 = 1
                      | f - i == s = 2
                      | otherwise = -1
                if f > i && len < tiles && d >= 0 && not (testBit (v .|. v `shiftR` 4) d)
                  then do
                    ok <- setSide s l i d False
                    if ok then rule rest else pure False
                  else rule rest
          ok1 <- rule ends
          ok2 <- if ok1 then propagate inp l else pure False
          if not ok2
            then pure 0
            else maybe 0 id <$> search inp l s

sumM :: [Int] -> (Int -> ST s Int) -> ST s Int
sumM xs f = go xs 0
  where
    go [] !acc = pure acc
    go (y : ys) !acc = f y >>= \v -> go ys (acc + v)

-- | A closed loop among the known connections is only valid if it is the complete answer.
closedLoop :: Input -> Arr8 s -> Int -> Int -> ST s Int
closedLoop inp@(Input _ _ s n _) st tiles conn
  | conn /= tiles = pure 0
  | otherwise = do
      vs <- mapM (unsafeRead st) [0 .. n - 1]
      if any (\v -> v /= 0xFF && pop4 v /= 2) vs
        then pure 0
        else do
          let start = length (takeWhile (== 0xFF) vs)
              go !cur !came !cnt = do
                v <- unsafeRead st cur
                let d = countTrailingZeros ((v .&. 15) .&. complement came)
                    nxt = cur + offset s d
                if nxt == start then pure (cnt + 1) else go nxt (1 `shiftL` (d `xor` 2)) (cnt + 1)
          cnt <- go start 0 0
          if cnt == tiles then boardCost inp st else pure 0

push :: L s -> Int -> ST s ()
push l i = do
  q <- unsafeRead (lQueued l) i
  v <- unsafeRead (lSt l) i
  when (q == 0 && act v /= 0) $ do
    unsafeWrite (lQueued l) i 1
    t <- unsafeRead (lTop l) 0
    unsafeWrite (lStack l) t i
    unsafeWrite (lTop l) 0 (t + 1)

clearStack :: L s -> ST s ()
clearStack l = do
  t <- unsafeRead (lTop l) 0
  forM_ [0 .. t - 1] $ \k -> unsafeRead (lStack l) k >>= \i -> unsafeWrite (lQueued l) i 0
  unsafeWrite (lTop l) 0 0

-- | Writes side d of tile i (and the opposite side of its neighbour); False on a contradiction.
setSide :: Int -> L s -> Int -> Int -> Bool -> ST s Bool
setSide s l i d connect = do
  let j = i + offset s d
      o = d `xor` 2
      st = lSt l
  vi <- unsafeRead st i
  vj <- unsafeRead st j
  if connect
    then
      if testBit vi (d + 4) || testBit vj (o + 4) || pop4 vi >= 2 || pop4 vj >= 2
        then pure False
        else do
          unsafeWrite st i (vi .|. 1 `shiftL` d)
          unsafeWrite st j (vj .|. 1 `shiftL` o)
          push l i >> push l j
          join s l i j
    else
      if testBit vi d || testBit vj o
        then pure False
        else do
          unsafeWrite st i (vi .|. 16 `shiftL` d)
          unsafeWrite st j (vj .|. 16 `shiftL` o)
          push l i >> push l j
          pure True

-- | Path bookkeeping for a new connection a-b; a tile with one connection now was a path of its own.
join :: Int -> L s -> Int -> Int -> ST s Bool
join s l a b = do
  va <- unsafeRead (lSt l) a
  vb <- unsafeRead (lSt l) b
  let soloA = pop4 va == 1
      soloB = pop4 vb == 1
  ea <- if soloA then pure a else unsafeRead (lEnd l) a
  eb <- if soloB then pure b else unsafeRead (lEnd l) b
  if ea == b
    then (== lTiles l) <$> unsafeRead (lLen l) a -- closes a loop: only the loop through every tile
    else do
      la <- if soloA then pure 1 else unsafeRead (lLen l) a
      lb <- if soloB then pure 1 else unsafeRead (lLen l) b
      let len = la + lb
      unsafeWrite (lEnd l) ea eb >> unsafeWrite (lEnd l) eb ea
      unsafeWrite (lLen l) ea len >> unsafeWrite (lLen l) eb len
      let diff = eb - ea
          d
            | diff == 1 = 1
            | diff == -1 = 3
            | diff == s = 2
            | diff == negate s = 0
            | otherwise = -1
      if len < lTiles l && d >= 0
        then do
          v <- unsafeRead (lSt l) ea
          if testBit (v .|. v `shiftR` 4) d then pure True else setSide s l ea d False
        else pure True

propagate :: Input -> L s -> ST s Bool
propagate inp l = loop
  where
    loop = do
      t <- unsafeRead (lTop l) 0
      if t == 0
        then pure True
        else do
          i <- unsafeRead (lStack l) (t - 1)
          unsafeWrite (lTop l) 0 (t - 1)
          unsafeWrite (lQueued l) i 0
          v <- unsafeRead (lSt l) i
          let a = act v
          if a == 0
            then loop
            else
              if a == contra
                then clearStack l >> pure False
                else do
                  ok <- sides i a 0
                  if ok then loop else clearStack l >> pure False
    sides !i !a !d
      | d == 4 = pure True
      | not (testBit a d || testBit a (d + 4)) = sides i a (d + 1)
      | otherwise = do
          v <- unsafeRead (lSt l) i
          if testBit (v .|. v `shiftR` 4) d
            then sides i a (d + 1) -- decided meanwhile (by a join)
            else do
              ok <- setSide (stride inp) l i d (testBit a d)
              if ok then sides i a (d + 1) else pure False

-- | Depth-first search over the sides left unknown (east / south, row-major from @from@); a failed guess is undone by
-- restoring snapshots of the three arrays (only used when the propagation leaves sides open).
search :: Input -> L s -> Int -> ST s (Maybe Int)
search inp@(Input _ _ s n _) l from = do
  let find !i
        | i >= n - s = pure Nothing
        | otherwise = do
            v <- unsafeRead (lSt l) i
            if complement (v .|. v `shiftR` 4) .&. 6 /= 0 then pure (Just (i, v)) else find (i + 1)
  open <- find from
  case open of
    Nothing -> Just <$> boardCost inp (lSt l)
    Just (i, v) -> do
      let d = if complement (v .|. v `shiftR` 4) .&. 2 /= 0 then 1 else 2
      snapSt <- copy8 (lSt l)
      snapEnd <- copyI (lEnd l)
      snapLen <- copyI (lLen l)
      let attempt connect = do
            ok <- setSide s l i d connect
            ok2 <- if ok then propagate inp l else pure False
            r <- if ok2 then search inp l i else pure Nothing
            case r of
              Just _ -> pure r
              Nothing -> do
                clearStack l
                restore8 snapSt (lSt l) >> restoreI snapEnd (lEnd l) >> restoreI snapLen (lLen l)
                pure Nothing
      r1 <- attempt True
      case r1 of
        Just _ -> pure r1
        Nothing -> attempt False
  where
    copy8 a = do
      b <- newArray_ (0, n - 1) :: ST s (Arr8 s)
      loopFromTo 0 n (\k -> unsafeRead a k >>= unsafeWrite b k)
      pure b
    copyI a = do
      b <- newArray_ (0, n - 1) :: ST s (ArrI s)
      loopFromTo 0 n (\k -> unsafeRead a k >>= unsafeWrite b k)
      pure b
    restore8 src dst = loopFromTo 0 n (\k -> unsafeRead src k >>= unsafeWrite dst k)
    restoreI src dst = loopFromTo 0 n (\k -> unsafeRead src k >>= unsafeWrite dst k)
