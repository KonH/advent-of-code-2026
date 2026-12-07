-- | Day __D__ solution. TODO: describe the approach.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input, parse, part1, part2) where

type Input = [String]

parse :: String -> Input
parse = lines

part1 :: Input -> String
part1 _ = show (0 :: Int)

part2 :: Input -> String
part2 _ = show (0 :: Int)
