{-# LANGUAGE BangPatterns #-}
-- | Day 10: Icy Expanse. Every region is a grid maze with robots ('@') and shelters ('S').
--
-- Part 1: the cheapest way to bring one robot to one shelter is its shortest path (BFS); a region then needs the
-- cheapest one-to-one assignment of robots to shelters, a dynamic programme over subsets of used shelters.
--
-- Part 2 (broadcast): every robot is alone in its walled-off maze, so a region is a product of small deterministic
-- automata. A* searches the joint state with the admissible heuristic "max over all robot pairs of the exact
-- remaining distance of that pair alone", precomputed by reverse BFS over each pair's product state space.
-- parse returns a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input, Region (..), parse, regionCost, broadcastCost, part1, part2) where

import Control.DeepSeq (NFData (..))
import Control.Monad (forM_)
import Control.Monad.ST (ST)
import Data.Array (Array, accumArray, listArray, (!))
import Data.Array.ST (STUArray, newArray, readArray, runSTUArray, writeArray)
import Data.Array.Unboxed (UArray, bounds, inRange)
import qualified Data.Array.Unboxed as U
import qualified Data.Set as Set
import Data.Bits (popCount, shiftL, testBit, xor)
import qualified Data.Map.Strict as M
import Data.Sequence (Seq (..), (|>))
import qualified Data.Sequence as Seq

type Pos = (Int, Int)

-- | One maze: the tiles as an unboxed array indexed (row, column) plus robot and shelter positions.
data Region = Region
  { grid     :: !(UArray Pos Char)
  , robots   :: ![Pos]
  , shelters :: ![Pos]
  }

instance NFData Region where
  rnf (Region g rs ss) = g `seq` rnf rs `seq` rnf ss

type Input = [Region]

parse :: String -> Input
parse = map region . splitBlocks . map trim . lines
  where
    trim = reverse . dropWhile (`elem` "\r ") . reverse

splitBlocks :: [String] -> [[String]]
splitBlocks ls = case break null (dropWhile null ls) of
  ([], _) -> []
  (block, rest) -> block : splitBlocks rest

region :: [String] -> Region
region rows = Region g [p | (p, '@') <- tiles] [p | (p, 'S') <- tiles]
  where
    h = length rows
    w = maximum (map length rows)
    tiles = [((r, c), ch) | (r, row) <- zip [0 ..] rows, (c, ch) <- zip [0 ..] (take w (row ++ repeat '#'))]
    g = U.array ((0, 0), (h - 1, w - 1)) tiles

-- | Moves from the start to every reachable tile.
bfs :: UArray Pos Char -> Pos -> M.Map Pos Int
bfs g start = go (Seq.singleton start) (M.singleton start 0)
  where
    go Empty dist = dist
    go ((r, c) :<| queue) dist =
      let d = dist M.! (r, c) + 1
          next = [p | p <- [(r - 1, c), (r + 1, c), (r, c - 1), (r, c + 1)],
                      inRange (bounds g) p, g U.! p /= '#', not (M.member p dist)]
       in go (foldl (|>) queue next) (foldr (`M.insert` d) dist next)

-- | Minimum total cost of giving every robot (row) its own shelter (column). best ! mask = cheapest way for the
-- first popCount mask robots to occupy exactly the shelters in mask (a lazy array, filled on demand).
minAssignment :: [[Maybe Int]] -> Int
minAssignment cost = minimum [v | m <- [0 .. full], popCount m == nRobots, Just v <- [best ! m]]
  where
    nRobots = length cost
    nShelters = case cost of
      (row : _) -> length row
      [] -> 0
    full = (1 `shiftL` nShelters) - 1 :: Int
    costA = listArray ((0, 0), (max 0 (nRobots - 1), max 0 (nShelters - 1))) (concat cost) :: Array Pos (Maybe Int)
    best = listArray (0, full) (map cell [0 .. full]) :: Array Int (Maybe Int)
    cell 0 = Just 0
    cell m
      | popCount m > nRobots = Nothing
      | otherwise = case [b + c | j <- [0 .. nShelters - 1], testBit m j,
                                  Just b <- [best ! (m `xor` (1 `shiftL` j))],
                                  Just c <- [costA ! (popCount m - 1, j)]] of
          [] -> Nothing
          vs -> Just (minimum vs)

-- | Fewest instructions that bring every robot of a region into its own shelter.
regionCost :: Region -> Int
regionCost (Region g rs ss) = minAssignment [[M.lookup s dist | s <- ss] | r <- rs, let dist = bfs g r]

part1 :: Input -> String
part1 = show . product . map (toInteger . regionCost)

-- | One robot's connected component: moves ! (tile, dir) -> tile, the robot starts on tile 0, goal ! tile for shelters.
data Maze = Maze
  { size  :: !Int
  , moves :: !(UArray (Int, Int) Int)
  , goal  :: !(UArray Int Bool)
  }

dirs :: [Pos]
dirs = [(-1, 0), (1, 0), (0, -1), (0, 1)]

-- | Splits a region into the components of its robots (each robot must be alone in its component).
mazes :: Region -> [Maze]
mazes (Region g rs ss) = go Set.empty rs
  where
    open p = inRange (bounds g) p && g U.! p /= '#'
    step (r, c) (dr, dc) = (r + dr, c + dc)
    shelterSet = Set.fromList ss
    go _ [] = []
    go owned (robot : rest)
      | robot `Set.member` owned = error "two robots share one maze"
      | otherwise = maze : go (foldr Set.insert owned tiles) rest
      where
        tiles = flood [robot] (Set.singleton robot)
        flood [] _ = []
        flood (p : queue) seen =
          let next = [q | q <- map (step p) dirs, open q, not (Set.member q seen)]
           in p : flood (queue ++ next) (foldr Set.insert seen next)
        index = M.fromList (zip tiles [0 ..])
        n = length tiles
        maze = Maze n
          (U.listArray ((0, 0), (n - 1, 3))
             [M.findWithDefault i (step t d) index | (i, t) <- zip [0 ..] tiles, d <- dirs])
          (U.listArray (0, n - 1) [t `Set.member` shelterSet | t <- tiles])

-- | Exact broadcast distance to a joint goal for robots a and b alone, per state x * size b + y (-1: never).
pairDistances :: Maze -> Maze -> UArray Int Int
pairDistances a b = runSTUArray bfsST
  where
    nb = size b
    preds m = accumArray (flip (:)) [] ((0, 0), (3, size m - 1))
                [((d, moves m U.! (t, d)), t) | t <- [0 .. size m - 1], d <- [0 .. 3]] :: Array (Int, Int) [Int]
    pa = preds a
    pb = preds b
    bfsST :: ST s (STUArray s Int Int)
    bfsST = do
      dist <- newArray (0, size a * nb - 1) (-1) :: ST s (STUArray s Int Int)
      let starts = [x * nb + y | x <- [0 .. size a - 1], goal a U.! x, y <- [0 .. nb - 1], goal b U.! y]
      forM_ starts $ \s -> writeArray dist s 0
      let loop [] [] = pure ()
          loop [] next = loop (reverse next) []
          loop (s : queue) next = do
            nd <- (+ 1) <$> readArray dist s
            let (x, y) = s `divMod` nb
                cands = [px * nb + py | d <- [0 .. 3], px <- pa ! (d, x), py <- pb ! (d, y)]
                visit acc c = do
                  old <- readArray dist c
                  if old /= -1 then pure acc else writeArray dist c nd >> pure (c : acc)
            next' <- foldlM' visit next cands
            loop queue next'
      loop starts []
      pure dist
    foldlM' f z0 xs = go' z0 xs
      where
        go' !z [] = pure z
        go' !z (y : ys) = f z y >>= \z' -> go' z' ys

-- | Fewest broadcast instructions after which every robot of a region sits in a shelter.
broadcastCost :: Region -> Int
broadcastCost reg
  | null ms = 0
  | otherwise = search (Set.singleton (h start, 0, start)) (M.singleton start 0)
  where
    ms = mazes reg
    k = length ms
    msA = listArray (0, k - 1) ms :: Array Int Maze
    pairs
      | k == 1 = [(0, 0, size (msA ! 0), pairDistances (msA ! 0) (msA ! 0))]
      | otherwise = [(i, j, size (msA ! j), pairDistances (msA ! i) (msA ! j)) | i <- [0 .. k - 1], j <- [i + 1 .. k - 1]]
    -- a joint state is one tile index per robot; -1 marks a pair that can never finish
    h :: UArray Int Int -> Int
    h s = foldr (\(i, j, nb, dist) acc -> let v = dist U.! (s U.! i * nb + s U.! j)
                                          in if v < 0 || acc < 0 then -1 else max v acc) 0 pairs
    start = U.listArray (0, k - 1) (replicate k 0) :: UArray Int Int
    isGoal s = and [goal m U.! (s U.! i) | (i, m) <- zip [0 ..] ms]
    search open best = case Set.minView open of
      Nothing -> error "the robots can never all be in shelters at once"
      Just ((_, g, s), rest)
        | g > best M.! s -> search rest best
        | isGoal s -> g
        | otherwise ->
            let succs = [ (g + 1 + hv, g + 1, n)
                        | d <- [0 .. 3]
                        , let n = U.listArray (0, k - 1) [moves m U.! (s U.! i, d) | (i, m) <- zip [0 ..] ms]
                        , maybe True (> g + 1) (M.lookup n best)
                        , let hv = h n, hv >= 0 ]
                open' = foldr Set.insert rest succs
                best' = foldr (\(_, g', n) -> M.insert n g') best succs
             in search open' best'

part2 :: Input -> String
part2 = show . product . map (toInteger . broadcastCost)

