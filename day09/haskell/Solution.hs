{-# LANGUAGE BangPatterns #-}
-- | Day 9: Peaceful Parlor. Every trace connects in exactly two of the four directions and connections are mutual, so
-- each side of each trace tile has an edge state: connected, not connected or unknown. Local rules (mirroring across
-- shared edges, and the degree rule "exactly two connections") are propagated with a work queue until stable; tiles
-- whose four sides are decided then have a known shape.
module Solution (Input, Board (..), parse, part1, part2, deduce) where

import Control.DeepSeq (NFData (..))
import Control.Monad (forM_, when)
import Control.Monad.ST (ST, runST)

import Data.Array.ST (STUArray, freeze, newArray, readArray, writeArray)
import Data.Array.Unboxed (UArray, accumArray, bounds, listArray, (!))
import Data.Bits ((.&.), (.|.), complement, popCount, shiftL, xor)
import Data.Sequence (Seq (..), (|>))
import qualified Data.Sequence as Seq
import Data.Word (Word8)

allSides :: Word8
allSides = 0b1111

-- | Grid with a one-tile border of obstructions, stored flat (row-major, stride = width + 2).
-- @known@ holds the port mask of tiles given in the input (bit 0 = N, 1 = E, 2 = S, 3 = W), 0 for '.'.
data Board = Board
  { height :: !Int
  , width  :: !Int
  , stride :: !Int
  , obst   :: !(UArray Int Word8)
  , known  :: !(UArray Int Word8)
  }

instance NFData Board where
  rnf (Board h w s o k) = h `seq` w `seq` s `seq` o `seq` k `seq` ()

type Input = Board

portMask :: Char -> Word8
portMask ch = case ch of
  '|' -> 0b0101
  '-' -> 0b1010
  'F' -> 0b0110
  '7' -> 0b1100
  'L' -> 0b0011
  'J' -> 0b1001
  _   -> 0

-- | Base print time of the shape with this port mask (0 if the mask is not a shape).
cost :: Word8 -> Int
cost mask = case mask of
  0b0101 -> 2   -- |
  0b1010 -> 3   -- -
  0b0110 -> 5   -- F
  0b1100 -> 7   -- 7
  0b0011 -> 11  -- L
  0b1001 -> 13  -- J
  _      -> 0

parse :: String -> Input
parse text = Board h w st obstA knownA
  where
    rows = filter (not . null) (map trim (lines text))
    trim = reverse . dropWhile (`elem` "\r ") . reverse
    h = length rows
    w = case rows of
      (r : _) -> length r
      [] -> 0
    st = w + 2
    n = st * (h + 2)
    cells = [ ((r + 1) * st + c + 1, ch) | (r, row) <- zip [0 ..] rows, (c, ch) <- zip [0 ..] row, ch /= '#' ]
    obstA = accumArray (\_ v -> v) 1 (0, n - 1) [ (i, 0) | (i, _) <- cells ]
    knownA = accumArray (\_ v -> v) 0 (0, n - 1) [ (i, portMask ch) | (i, ch) <- cells ]

type Arr s = STUArray s Int Word8

-- | Propagate the edge states; returns (yes, no) masks per padded cell.
deduce :: Board -> (UArray Int Word8, UArray Int Word8)
deduce b = runST $ do
  let n = stride b * (height b + 2)
      dirs = [-stride b, 1, stride b, -1] :: [Int]
      opp = [4, 8, 1, 2] :: [Word8]
      isObst i = obst b ! i /= 0
  yes <- newArray (0, n - 1) 0 :: ST s (Arr s)
  no <- newArray (0, n - 1) 0 :: ST s (Arr s)
  queued <- newArray (0, n - 1) 0 :: ST s (Arr s)
  let push i q = do
        inq <- readArray queued i
        if inq /= 0 then pure q else writeArray queued i 1 >> pure (q |> i)
      initCell i
        | isObst i = pure ()
        | otherwise = do
            let k = known b ! i
                blocked = foldr (\(d, off) acc -> if isObst (i + off) then acc .|. (1 `shiftL` d) else acc)
                                0 (zip [0 :: Int ..] dirs)
            writeArray yes i k
            writeArray no i (blocked .|. (if k /= 0 then allSides `xor` k else 0))
      -- copy edge states of cell i to its neighbours; re-queue neighbours that changed
      mirror i y m q = go q (zip3 [0 :: Int ..] dirs opp)
        where
          go acc [] = pure acc
          go acc ((d, off, obit) : rest)
            | isObst j = go acc rest
            | otherwise = do
                yj <- readArray yes j
                nj <- readArray no j
                let cy = y .&. bit /= 0 && yj .&. obit == 0
                    cn = m .&. bit /= 0 && nj .&. obit == 0
                when cy (writeArray yes j (yj .|. obit))
                when cn (writeArray no j (nj .|. obit))
                acc' <- if cy || cn then push j acc else pure acc
                go acc' rest
            where
              j = i + off
              bit = 1 `shiftL` d
      loop q = case q of
        Seq.Empty -> pure ()
        i :<| rest -> do
          writeArray queued i 0
          y0 <- readArray yes i
          m0 <- readArray no i
          q1 <- mirror i y0 m0 rest
          y <- readArray yes i
          m <- readArray no i
          let poss = allSides .&. complement m
              y' = if y /= poss && popCount poss == 2 then poss else y
              m' = if m /= (allSides `xor` y') && popCount y' == 2 then allSides `xor` y' else m
          q2 <- if y' /= y || m' /= m
                  then writeArray yes i y' >> writeArray no i m' >> push i q1
                  else pure q1
          loop q2
  forM_ [0 .. n - 1] initCell
  forM_ [ i | i <- [0 .. n - 1], not (isObst i) ] (\i -> writeArray queued i 1)
  loop (Seq.fromList [ i | i <- [0 .. n - 1], not (isObst i) ])
  yf <- freeze yes
  nf <- freeze no
  pure (yf, nf)

part1 :: Input -> String
part1 b = show total
  where
    (yes, no) = deduce b
    st = stride b
    total = sum
      [ cost (yes ! i) * (1 + r + 1000 * c)
      | r <- [0 .. height b - 1], c <- [0 .. width b - 1]
      , let i = (r + 1) * st + c + 1
      , obst b ! i == 0
      , yes ! i .|. (no ! i) == allSides
      ]


-- ---------- Part 2: one single closed loop ----------
-- Depth-first search over the edges left undecided by the local rules (fixed order, "connected" tried first).
-- A union-find with undo rejects every connected edge that closes a cycle unless the cycle contains every trace tile.

oppD :: Int -> Int
oppD d = [2, 3, 0, 1] !! d

data LS s = LS
  { lsYes, lsNo, lsQueued :: !(STUArray s Int Word8)
  , lsQueue :: !(STUArray s Int Int)       -- work queue (ring handled by head/tail)
  , lsQHead, lsQTail :: !(STUArray s Int Int)
  , lsTrail :: !(STUArray s Int Int)       -- triples (cell, old yes, old no)
  , lsTrailLen :: !(STUArray s Int Int)
  , lsUf :: !(STUArray s Int Int)          -- pairs (child, parent size); child -1: redundant union
  , lsUfLen :: !(STUArray s Int Int)
  , lsParent, lsSize :: !(STUArray s Int Int)
  , lsN :: !Int
  , lsTraces :: !Int
  , lsCells :: ![(Int, Int, Int)]  -- (row, col, padded index) of every trace tile
  }

pop4 :: Word8 -> Int
pop4 x = popCount (x .&. 0b1111)

getI :: STUArray s Int Int -> Int -> ST s Int
getI = readArray

putI :: STUArray s Int Int -> Int -> Int -> ST s ()
putI = writeArray

pushQ :: Board -> LS s -> Int -> ST s ()
pushQ b ls i = when (obst b ! i == 0) $ do
  q <- readArray (lsQueued ls) i
  when (q == 0) $ do
    writeArray (lsQueued ls) i 1
    t <- getI (lsQTail ls) 0
    writeArray (lsQueue ls) t i
    putI (lsQTail ls) 0 (t + 1)

findP :: LS s -> Int -> ST s Int
findP ls a = do
  p <- getI (lsParent ls) a
  if p == a then pure a else findP ls p

unionP :: LS s -> Int -> Int -> ST s Bool
unionP ls a0 b0 = do
  a1 <- findP ls a0
  b1 <- findP ls b0
  if a1 == b1
    then do
      sz <- getI (lsSize ls) a1
      if sz /= lsTraces ls
        then pure False
        else pushUf (-1) (-1) >> pure True
    else do
      sa <- getI (lsSize ls) a1
      sb <- getI (lsSize ls) b1
      let (a, b, big) = if sa < sb then (b1, a1, sb) else (a1, b1, sa)
      pushUf b big
      putI (lsParent ls) b a
      putI (lsSize ls) a (sa + sb)
      pure True
  where
    pushUf x y = do
      l <- getI (lsUfLen ls) 0
      writeArray (lsUf ls) (2 * l) x
      writeArray (lsUf ls) (2 * l + 1) y
      putI (lsUfLen ls) 0 (l + 1)

recordTrail :: LS s -> Int -> Word8 -> Word8 -> ST s ()
recordTrail ls cell y m = do
  l <- getI (lsTrailLen ls) 0
  writeArray (lsTrail ls) (3 * l) cell
  writeArray (lsTrail ls) (3 * l + 1) (fromIntegral y)
  writeArray (lsTrail ls) (3 * l + 2) (fromIntegral m)
  putI (lsTrailLen ls) 0 (l + 1)

-- | Sets side d of cell i and the opposite side of its neighbour to 1 = connected / 2 = not connected.
setSide :: Board -> LS s -> Int -> Int -> Word8 -> ST s Bool
setSide b ls i d value = do
  let j = i + dirs !! d
      od = oppD d
  yi <- readArray (lsYes ls) i
  ni <- readArray (lsNo ls) i
  let newly = (yi .|. ni) .&. (1 `shiftL` d) == 0
  ok1 <- side i d
  ok2 <- if ok1 then side j od else pure False
  ok3 <- if ok2 && value == 1 && newly then unionP ls i j else pure ok2
  when ok3 $ pushQ b ls i >> pushQ b ls j
  pure ok3
  where
    dirs = [-stride b, 1, stride b, -1]
    side cell bd = do
      let bit = 1 `shiftL` bd
      y <- readArray (lsYes ls) cell
      m <- readArray (lsNo ls) cell
      if (y .|. m) .&. bit /= 0
        then pure (((if value == 1 then y else m) .&. bit) /= 0)
        else do
          recordTrail ls cell y m
          if value == 1 then writeArray (lsYes ls) cell (y .|. bit) else writeArray (lsNo ls) cell (m .|. bit)
          pure True

propagateL :: Board -> LS s -> ST s Bool
propagateL b ls = do
  h <- getI (lsQHead ls) 0
  t <- getI (lsQTail ls) 0
  if h >= t
    then pure True
    else do
      i <- getI (lsQueue ls) h
      putI (lsQHead ls) 0 (h + 1)
      writeArray (lsQueued ls) i 0
      okm <- mirror 0 i
      if not okm then pure False else do
        y0 <- readArray (lsYes ls) i
        m0 <- readArray (lsNo ls) i
        if pop4 y0 > 2 || pop4 (allSides .&. complement (y0 .|. m0)) + pop4 y0 < 2
          then pure False
          else do
            let poss = allSides .&. complement m0
            ok1 <- if y0 /= poss && pop4 poss == 2 then setBits i poss 1 0 else pure True
            y1 <- readArray (lsYes ls) i
            m1 <- readArray (lsNo ls) i
            ok2 <- if ok1 && m1 /= (allSides `xor` y1) && pop4 y1 == 2 then setBits i (allSides `xor` y1) 2 0 else pure ok1
            if ok2 then propagateL b ls else pure False
  where
    dirs = [-stride b, 1, stride b, -1]
    mirror d i
      | d == 4 = pure True
      | otherwise = do
          let j = i + dirs !! d
          if obst b ! j /= 0
            then mirror (d + 1) i
            else do
              let bit = 1 `shiftL` d
                  obit = 1 `shiftL` oppD d
              yi <- readArray (lsYes ls) i
              ni <- readArray (lsNo ls) i
              yj <- readArray (lsYes ls) j
              nj <- readArray (lsNo ls) j
              oka <- if yi .&. bit /= 0 && yj .&. obit == 0 then setSide b ls j (oppD d) 1 else pure True
              okb <- if oka && ni .&. bit /= 0 && nj .&. obit == 0 then setSide b ls j (oppD d) 2 else pure oka
              if okb then mirror (d + 1) i else pure False
    -- set all sides in mask that are not yet `value`
    setBits i mask value d
      | d == 4 = pure True
      | mask .&. (1 `shiftL` d) == 0 = setBits i mask value (d + 1)
      | otherwise = do
          y <- readArray (lsYes ls) i
          m <- readArray (lsNo ls) i
          let have = if value == 1 then y else m
          ok <- if have .&. (1 `shiftL` d) == 0 then setSide b ls i d value else pure True
          if ok then setBits i mask value (d + 1) else pure False

rollback :: LS s -> Int -> Int -> ST s ()
rollback ls t u = do
  lt <- getI (lsTrailLen ls) 0
  downFrom (lt - 1) t $ \k -> do
    cell <- getI (lsTrail ls) (3 * k)
    y <- getI (lsTrail ls) (3 * k + 1)
    m <- getI (lsTrail ls) (3 * k + 2)
    writeArray (lsYes ls) cell (fromIntegral y)
    writeArray (lsNo ls) cell (fromIntegral m)
  putI (lsTrailLen ls) 0 t
  lu <- getI (lsUfLen ls) 0
  downFrom (lu - 1) u $ \k -> do
    child <- getI (lsUf ls) (2 * k)
    ps <- getI (lsUf ls) (2 * k + 1)
    when (child >= 0) $ do
      a <- getI (lsParent ls) child
      putI (lsSize ls) a ps
      putI (lsParent ls) child child
  putI (lsUfLen ls) 0 u
  putI (lsQHead ls) 0 0
  putI (lsQTail ls) 0 0
  downFrom (lsN ls - 1) 0 $ \i -> writeArray (lsQueued ls) i 0

-- | @downFrom hi lo f@ runs @f hi, f (hi - 1), ..., f lo@ (a plain loop, no intermediate list).
downFrom :: Int -> Int -> (Int -> ST s ()) -> ST s ()
downFrom !hi !lo f
  | hi < lo = pure ()
  | otherwise = f hi >> downFrom (hi - 1) lo f


initialL :: Board -> LS s -> ST s Bool
initialL b ls = go (lsCells ls)
  where
    dirs = [-stride b, 1, stride b, -1]
    go [] = propagateL b ls
    go ((_, _, i) : rest) = do
      ok <- sides i 0
      if ok then go rest else pure False
    sides i d
      | d == 4 = pure True
      | otherwise = do
          let k = known b ! i
          ok <- if obst b ! (i + dirs !! d) /= 0
                  then setSide b ls i d 2
                  else if k /= 0 then setSide b ls i d (if k .&. (1 `shiftL` d) /= 0 then 1 else 2) else pure True
          if ok then sides i (d + 1) else pure False

decided :: LS s -> Int -> Int -> ST s Bool
decided ls i d = do
  y <- readArray (lsYes ls) i
  m <- readArray (lsNo ls) i
  pure ((y .|. m) .&. (1 `shiftL` d) /= 0)

-- | Edges (east/south of each trace tile) still undecided after the initial local propagation.
undecidedEdges :: Board -> LS s -> ST s [(Int, Int)]
undecidedEdges b ls = fmap concat . mapM
  (\(_, _, i) -> fmap concat . mapM
      (\d -> do
          dn <- decided ls i d
          pure [(i, d) | not dn && obst b ! (i + dirs !! d) == 0])
      $ [1, 2])
  $ lsCells ls
  where
    dirs = [-stride b, 1, stride b, -1]

searchL :: Board -> LS s -> UArray Int Int -> UArray Int Int -> Int -> ST s Int
searchL b ls eCell eDir pos0 = skip pos0
  where
    !count = let (_, hi) = bounds eCell in hi + 1
    skip !pos
      | pos >= count = printTime
      | otherwise = do
          let i = eCell ! pos
              d = eDir ! pos
          dn <- decided ls i d
          if dn then skip (pos + 1) else branch pos i d
    branch pos i d = do
      t <- getI (lsTrailLen ls) 0
      u <- getI (lsUfLen ls) 0
      !a <- tryV t u pos i d 1
      !c <- tryV t u pos i d 2
      pure (a + c)
    tryV t u pos i d value = do
      ok <- setSide b ls i d value
      ok2 <- if ok then propagateL b ls else pure False
      r <- if ok2 then searchL b ls eCell eDir (pos + 1) else pure 0
      rollback ls t u
      pure r
    printTime = do
      ys <- mapM (\(_, _, i) -> readArray (lsYes ls) i) (lsCells ls)
      pure $ sum [ cost y * (1 + r + 1000 * c) | ((r, c, _), y) <- zip (lsCells ls) ys ]

newLS :: Board -> ST s (LS s)
newLS b = do
  let n = stride b * (height b + 2)
      cs = [ (r, c, (r + 1) * stride b + c + 1)
           | r <- [0 .. height b - 1], c <- [0 .. width b - 1], obst b ! ((r + 1) * stride b + c + 1) == 0 ]
      cap = 16 * n + 1024  -- queue pushes along one search path (each push follows a newly decided side)
      trailCap = 8 * n + 1024  -- every side of every cell is recorded at most once per path
      ufCap = 4 * n + 1024
  yes <- newArray (0, n - 1) 0
  no <- newArray (0, n - 1) 0
  qd <- newArray (0, n - 1) 0
  q <- newArray (0, cap - 1) 0
  qh <- newArray (0, 0) 0
  qt <- newArray (0, 0) 0
  tr <- newArray (0, 3 * trailCap - 1) 0
  tl <- newArray (0, 0) 0
  uf <- newArray (0, 2 * ufCap - 1) 0
  ul <- newArray (0, 0) 0
  par <- newArray (0, n - 1) 0
  sz <- newArray (0, n - 1) 1
  forM_ [0 .. n - 1] $ \i -> writeArray par i i
  pure (LS yes no qd q qh qt tr tl uf ul par sz n (length cs) cs)

part2 :: Input -> String
part2 b = show $ runST $ do
  ls <- newLS b
  ok <- initialL b ls
  if not ok
    then pure 0
    else do
      es <- undecidedEdges b ls
      let k = length es
          eCell = listArray (0, k - 1) (map fst es) :: UArray Int Int
          eDir = listArray (0, k - 1) (map snd es) :: UArray Int Int
      searchL b ls eCell eDir 0
