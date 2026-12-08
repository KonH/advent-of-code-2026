-- | Day __D__ solution (optimized set). TODO: describe the approach.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input, parse, part1, part2) where

import qualified Data.ByteString.Char8 as BS

type Input = [BS.ByteString]

parse :: BS.ByteString -> Input
parse = BS.lines

part1 :: Input -> String
part1 _ = show (0 :: Int)

part2 :: Input -> String
part2 _ = show (0 :: Int)
