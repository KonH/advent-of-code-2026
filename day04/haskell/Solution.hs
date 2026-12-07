-- | Day 4: the shortest printer program is the smallest period p whose residue classes have no colour conflict.
module Solution (Input, parse, part1, part2, minPeriod) where

import Data.Array.Unboxed (UArray, listArray, (!))

type Input = [String]

parse :: String -> Input
parse = words

-- | Every class @code[r], code[r+p], ...@ may contain at most one distinct readable colour ('?' is a wildcard).
-- Laziness makes 'all' stop at the first conflict.
fits :: UArray Int Char -> Int -> Int -> Bool
fits code len p = all consistent [[c | i <- [r, r + p .. len - 1], let c = code ! i, c /= '?'] | r <- [0 .. p - 1]]
  where
    consistent [] = True
    consistent (c : cs) = all (== c) cs

minPeriod :: String -> Int
minPeriod s = case filter (fits code len) [1 .. len - 1] of
  (p : _) -> p
  [] -> max len 1
  where
    len = length s
    code = listArray (0, len - 1) s

part1 :: Input -> String
part1 = show . sum . map minPeriod

part2 :: Input -> String
part2 = show . minPeriod . concat
