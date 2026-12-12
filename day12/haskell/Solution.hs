{-# LANGUAGE BangPatterns #-}
-- | Day 12: Unfathomable Workshop.
--
-- The map is room "T" expanded recursively eight times and then built from mundane rooms, each with one door in the
-- middle of every wall. A recursively expanded block also has its doors exactly in the middle of its sides, so every
-- room type gets a 4x4 door-to-door distance matrix per level: level 0 by BFS inside the mundane diagram, level k by
-- Dijkstra over the n x n grid of sub-blocks (node = sub-block + side) using the level k-1 matrices plus one step per
-- doorway. The answer is the root's left -> right distance after 1 + 8 levels.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution
  ( Input, Room (..), Side (..), Matrix
  , parse, mundaneDistances, expand, solve, part1, part2
  ) where

import Prelude hiding (Left, Right)
import Control.DeepSeq (NFData (..))
import Data.Array (Array, listArray, (!))
import Data.Ix (Ix)
import Data.List (isPrefixOf)
import Data.Maybe (fromMaybe)
import qualified Data.IntMap.Strict as IM
import qualified Data.Map.Strict as M
import qualified Data.Set as S

-- | Door sides, in the order used by every 4x4 distance matrix.
data Side = Top | Bottom | Left | Right
  deriving (Eq, Ord, Enum, Bounded, Ix, Show)

-- | One room type: recursive grid of names and mundane wall diagram.
data Room = Room { names :: !(Array (Int, Int) Char), walls :: !(Array (Int, Int) Char), size :: !Int }

instance NFData Room where
  rnf (Room a b n) = rnf a `seq` rnf b `seq` n `seq` ()

type Input = M.Map Char Room

-- | Door-to-door distances; 'Nothing' = not connected.
type Matrix = Array (Side, Side) (Maybe Int)

root :: Char
root = 'T'

expansions :: Int
expansions = 8

parse :: String -> Input
parse = M.fromList . go . lines
  where
    go ls = case dropWhile (not . ("Room \"" `isPrefixOf`)) ls of
      [] -> []
      (header : rest) ->
        let (body, more) = break ("Room \"" `isPrefixOf`) rest
            grid = filter (not . null) (map trim body)
            n = length grid `div` 2
            toArr g = listArray ((0, 0), (n - 1, n - 1)) (concat g)
         in (header !! 6, Room (toArr (take n grid)) (toArr (drop n grid)) n) : go more
    trim = filter (`notElem` " \r")

-- | Grid cell of each door in an n x n diagram.
doorCell :: Int -> Side -> (Int, Int)
doorCell n s = case s of
  Top -> (0, m)
  Bottom -> (n - 1, m)
  Left -> (m, 0)
  Right -> (m, n - 1)
  where m = n `div` 2

matrix :: (Side -> Side -> Maybe Int) -> Matrix
matrix f = listArray ((Top, Top), (Right, Right)) [f a b | a <- [minBound ..], b <- [minBound ..]]

-- | BFS from every door cell of a mundane diagram.
mundaneDistances :: Room -> Matrix
mundaneDistances (Room _ w n) = matrix (\a b -> M.lookup (doorCell n b) (bfs (doorCell n a)))
  where
    bfs start = loop (M.singleton start 0) [start] []
    loop seen [] [] = seen
    loop seen [] next = loop seen (reverse next) []
    loop seen (c@(y, x) : cur) next =
      let d = seen M.! c
          fresh = [ p | p@(py, px) <- [(y + 1, x), (y - 1, x), (y, x + 1), (y, x - 1)]
                      , py >= 0, py < n, px >= 0, px < n, w ! p == '.', not (M.member p seen) ]
          seen' = foldl' (\m p -> M.insert p (d + 1) m) seen fresh
       in loop seen' cur (reverse fresh ++ next)

-- | Row step, column step and the neighbour's side facing a door.
step :: Side -> (Int, Int, Side)
step Top = (-1, 0, Bottom)
step Bottom = (1, 0, Top)
step Left = (0, -1, Right)
step Right = (0, 1, Left)

-- | Door matrix of a block whose sub-blocks have the matrices in @dist@.
expand :: M.Map Char Matrix -> Room -> Matrix
expand dist (Room nm _ n) = matrix (\a b -> IM.lookup (entry b) (results !! fromEnum a))
  where
    key (i, j) s = (i * n + j) * 4 + fromEnum s
    entry s = key (doorCell n s) s
    results = [dijkstra (entry a) | a <- [minBound .. maxBound :: Side]]
    dijkstra src = go (IM.singleton src 0) (S.singleton (0, src))
    go !best queue = case S.minView queue of
      Nothing -> best
      Just ((d, node), rest)
        | d > IM.findWithDefault maxBound node best -> go best rest
        | otherwise ->
            let (cell, si) = node `divMod` 4
                (i, j) = cell `divMod` n
                side = toEnum si
                inner = dist M.! (nm ! (i, j))
                through = [ (cell * 4 + fromEnum o, d + c) | o <- [minBound ..], o /= side, Just c <- [inner ! (side, o)] ]
                (di, dj, facing) = step side
                (ni, nj) = (i + di, j + dj)
                doorway = [ (key (ni, nj) facing, d + 1) | ni >= 0, ni < n, nj >= 0, nj < n ]
                (best', queue') = foldl' relax (best, rest) (through ++ doorway)
             in go best' queue'
    relax (best, q) (v, nd)
      | nd < IM.findWithDefault maxBound v best = (IM.insert v nd best, S.insert (nd, v) q)
      | otherwise = (best, q)

-- | Fewest steps across the map after the given number of recursive expansions (-1 if impossible).
solve :: Input -> Int -> Int
solve rooms e = fromMaybe (-1) (final ! (Left, Right))
  where
    level0 = M.map mundaneDistances rooms
    -- +1: the root itself is deployed in recursive mode
    levels = iterate (\dist -> M.map (expand dist) rooms) level0
    final = (levels !! (e + 1)) M.! root

part1 :: Input -> String
part1 rooms = show (solve rooms expansions)

-- | Day 12 has no second puzzle: the last star is awarded for collecting all the others.
part2 :: Input -> String
part2 _ = show (0 :: Int)
