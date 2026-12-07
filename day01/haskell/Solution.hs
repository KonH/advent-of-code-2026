-- | Day 1: count every ID in a 'Data.Map', rank the distinct IDs by count, multiply the first three.
module Solution (Input, parse, part1, part2) where

import Data.List (sortOn)
import qualified Data.Map.Strict as M
import Data.Ord (Down (..))

type Input = [Int]

parse :: String -> Input
parse = map read . words

productOfThree :: Bool -> Input -> Int
productOfThree mostCommon ids = product . map fst . take 3 $ ranked
  where
    counts = M.toList (M.fromListWith (+) [(i, 1 :: Int) | i <- ids])
    ranked -- ties: smaller ID first
      | mostCommon = sortOn (\(i, c) -> (Down c, i)) counts
      | otherwise = sortOn (\(i, c) -> (c, i)) counts

part1 :: Input -> String
part1 = show . productOfThree True

part2 :: Input -> String
part2 = show . productOfThree False
