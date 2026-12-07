{-# LANGUAGE BangPatterns #-}
-- | Day 2: colours are indexes into the cycle "roygbv"; part 2 only needs how many of each colour there are.
module Solution (Input, parse, part1, part2) where

import Data.Char (isSpace)
import qualified Data.IntMap.Strict as IM
import Data.List (elemIndex, foldl')
import Data.Maybe (fromMaybe)

type Input = [Int]

palette :: String
palette = "roygbv"

n :: Int
n = length palette

parse :: String -> Input
parse = map colour . filter (not . isSpace)
  where colour c = fromMaybe (error ("unknown colour " ++ [c])) (elemIndex c palette)

-- | Distance to the next waypoint of colour @to@ (a full lap when it is the current colour).
step :: Int -> Int -> Int
step from to = case (to - from) `mod` n of
  0 -> n
  d -> d

part1 :: Input -> String
part1 = show . fst . foldl' move (0, 0)
  where move (!total, !pos) c = (total + step pos c, c)

part2 :: Input -> String
part2 prog = show (go 0 0 (IM.fromListWith (+) [(c, 1) | c <- prog]))
  where
    go :: Int -> Int -> IM.IntMap Int -> Int
    go !total pos counts =
      let total' = total + n * IM.findWithDefault 0 pos counts -- all remaining instructions of this colour: full laps
          counts' = IM.delete pos counts
       in case [c | k <- [1 .. n - 1], let c = (pos - k) `mod` n, IM.findWithDefault 0 c counts' > 0] of
            [] -> total'
            (c : _) -> go (total' + step pos c) c (IM.adjust (subtract 1) c counts')
