{-# LANGUAGE BangPatterns #-}
{-# OPTIONS_GHC -Wno-x-partial #-}
-- | Day 6 (optimized set).
--  * parse: two strict passes over the ByteString with 'unsafeIndex' (pass 1: the largest id, pass 2: wires
--    straight into fixed 4-slot unboxed adjacency rows in ST, with a per-wire duplicate test).
--  * part 1: no BFS - walk the main diagonal from a corner using local structure only (n/2 steps).
--  * part 2: no BFS and no grid - label the border once (side, index), then walk straight from each of the four
--    lights that matter (anchors 1, 2, 3 and the target) to the border; the border light reached and the step
--    count give its row and column. Then the 8 symmetries are tried as in the baseline.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input, Graph (..), parse, part1, part2, place) where

import Control.DeepSeq (NFData (..))
import Control.Monad (when)
import Control.Monad.ST (ST)
import Data.Array.Base (unsafeAt, unsafeRead, unsafeWrite)
import Data.Array.ST (STUArray, newArray)
import Data.Array.Unboxed (UArray, accumArray, bounds)
import qualified Data.ByteString as B
import qualified Data.ByteString.Unsafe as BU
import Control.Monad.ST (runST)
import Data.Array.Unsafe (unsafeFreeze)

data Graph = Graph
  { adj :: !(UArray Int Int) -- neighbours of id at 4*id .. 4*id+3, -1 = unused
  , deg :: !(UArray Int Int)
  , lights :: !Int
  }

type Input = Graph

instance NFData Graph where
  rnf g = adj g `seq` deg g `seq` lights g `seq` ()

-- | Calls @f acc number isHead@ for every number (isHead: followed by '-').
foldNumbers :: (a -> Int -> Bool -> a) -> a -> B.ByteString -> a
foldNumbers f acc0 bs = go 0 acc0
  where
    n = B.length bs
    go !i !acc
      | i >= n = acc
      | otherwise =
          let c = BU.unsafeIndex bs i
           in if c >= 48 && c <= 57 then num (i + 1) (fromIntegral c - 48) acc else go (i + 1) acc
    num !i !v !acc
      | i < n, let c = BU.unsafeIndex bs i, c >= 48 && c <= 57 = num (i + 1) (v * 10 + fromIntegral c - 48) acc
      | otherwise = let isHead = i < n && BU.unsafeIndex bs i == 45 in go (i + 1) (f acc v isHead)

parse :: B.ByteString -> Input
parse bs = runST build
  where
    maxId = foldNumbers (\m v _ -> max m v) 0 bs
    cap = maxId + 1
    build :: ST s Graph
    build = do
      a <- newArray (0, 4 * cap - 1) (-1) :: ST s (STUArray s Int Int)
      d <- newArray (0, cap - 1) 0 :: ST s (STUArray s Int Int)
      let link !x !y = do
            dup <- anyM (\k -> (== y) <$> unsafeRead a (4 * x + k))
            when (not dup && x /= y) $ do
              dx <- unsafeRead d x
              dy <- unsafeRead d y
              when (dx >= 4 || dy >= 4) $ error "not a grid: more than 4 wires"
              unsafeWrite a (4 * x + dx) y
              unsafeWrite a (4 * y + dy) x
              unsafeWrite d x (dx + 1)
              unsafeWrite d y (dy + 1)
          anyM p = go 0 where go k | k >= 4 = pure False | otherwise = p k >>= \r -> if r then pure True else go (k + 1)
          n = B.length bs
          -- pass 2: an explicit strict ST loop (head = the current line head)
          go !i !h
            | i >= n = pure ()
            | otherwise =
                let c = BU.unsafeIndex bs i
                 in if c >= 48 && c <= 57 then num (i + 1) (fromIntegral c - 48) h else go (i + 1) h
          num !i !v !h
            | i < n, let c = BU.unsafeIndex bs i, c >= 48 && c <= 57 = num (i + 1) (v * 10 + fromIntegral c - 48) h
            | i < n && BU.unsafeIndex bs i == 45 = go (i + 1) v
            | otherwise = link h v >> go (i + 1) h
      go 0 0
      af <- unsafeFreeze a
      df <- unsafeFreeze d
      pure (Graph af df (length [() | i <- [0 .. cap - 1], df `unsafeAt` i /= (0 :: Int)]))

isqrt :: Int -> Int
isqrt v = go 0 where go k = if (k + 1) * (k + 1) <= v then go (k + 1) else k

nbs :: Graph -> Int -> [Int]
nbs g x = [w | k <- [0 .. 3], let w = adj g `unsafeAt` (4 * x + k), w >= 0]

adjacent :: Graph -> Int -> Int -> Bool
adjacent g x y = any (== y) (nbs g x)

corner :: Graph -> Int
corner g = head [i | i <- [0 .. snd (bounds (deg g))], deg g `unsafeAt` i == 2]

commonExcept :: Graph -> Int -> Int -> Int -> Int
commonExcept g x y e = head [w | w <- nbs g x, w /= e, adjacent g y w]

part1 :: Input -> String
part1 g
  | n * n /= lights g || even n = error "expected an odd square"
  | n == 1 = show (head [i | i <- [0 .. snd (bounds (deg g))], deg g `unsafeAt` i /= 0])
  | otherwise = show (walk (n `div` 2 - 1) p0 q0)
  where
    n = isqrt (lights g)
    p0 = corner g
    q0 = case nbs g p0 of
      [x, y] -> commonExcept g x y p0
      _ -> error "not a corner"
    walk :: Int -> Int -> Int -> Int
    walk 0 _ q = q
    walk k p q = case [w | w <- nbs g q, not (adjacent g w p)] of
      [f0, f1] -> walk (k - 1) q (commonExcept g f0 f1 q)
      _ -> error "not a grid"

-- | Border labels: code = side * n + index (-1 = interior), side 0 starts at the corner through its first neighbour.
borderLabels :: Graph -> Int -> UArray Int Int
borderLabels g n = accumArray (\old new -> if old < 0 then new else old) (-1) (bounds (deg g)) ((c0, 0) : go c0 first 0 1)
  where
    c0 = corner g
    first = head (nbs g c0)
    go !prev !cur !side !i
      | cur == c0 = []
      | otherwise =
          let (side', i') = if i == n - 1 then (side + 1, 0) else (side, i)
              nxt = head [w | w <- nbs g cur, w /= prev, deg g `unsafeAt` w < 4]
           in (cur, side * n + i) : go cur nxt side' (i' + 1)

locate :: Graph -> UArray Int Int -> Int -> Int -> (Int, Int)
locate g label n light = coords
  where
    m = n - 1
    lab x = label `unsafeAt` x
    (code, k)
      | lab light >= 0 = (lab light, 0)
      | otherwise = straight light (head (nbs g light)) 1
    straight !prev !cur !steps
      | lab cur >= 0 = (lab cur, steps)
      | otherwise =
          let others = [y | x <- nbs g prev, x /= cur, y <- nbs g x]
              nxt = head [w | w <- nbs g cur, w /= prev, w `notElem` others]
           in straight cur nxt (steps + 1)
    (side, i) = code `divMod` n
    coords = case side of
      0 -> (k, i)
      1 -> (i, m - k)
      2 -> (m - k, m - i)
      _ -> (m - i, k)

place :: Graph -> [(Int, Int, Int)] -> Int -> (Int, Int)
place g anchors target = head (solutions ++ [error "no orientation matches the anchors"])
  where
    n = isqrt (lights g)
    label = borderLabels g n
    pos x
      | x > snd (bounds (deg g)) || deg g `unsafeAt` x == 0 = error "unknown light"
      | n == 1 = (0, 0)
      | otherwise = locate g label n x
    (oid, ox, oy) = head anchors
    (r0, c0) = pos oid
    (aid, ax, ay) = anchors !! 1
    positions = [(i, x, y, pos i) | (i, x, y) <- anchors]
    pt = pos target
    solutions =
      [ (ox + spacing * tx, oy + spacing * ty)
      | swap <- [False, True], sx <- [1, -1], sy <- [1, -1]
      , let offset (r, c) = let (dr, dc) = (r - r0, c - c0) in if swap then (sx * dc, sy * dr) else (sx * dr, sy * dc)
            (ux, uy) = offset (pos aid)
            spacing
              | ux /= 0 = (ax - ox) `quot` ux
              | uy /= 0 = (ay - oy) `quot` uy
              | otherwise = 0
      , spacing > 0
      , and [ox + spacing * qx == x && oy + spacing * qy == y | (_, x, y, p) <- positions, let (qx, qy) = offset p]
      , let (tx, ty) = offset pt
      ]

part2 :: Input -> String
part2 g = let (x, y) = place g [(1, 47, 30), (2, 29, 59), (3, 56, 35)] 2026 in show x ++ "," ++ show y
