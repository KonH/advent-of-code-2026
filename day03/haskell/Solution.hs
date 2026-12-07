{-# LANGUAGE BangPatterns #-}
-- | Day 3: every map row is an 'Integer' used as a bit set (bit c = tree in column c). A square is counted once by
-- its edge vector (dx, dy) with dx >= 1, dy >= 0; for a base row the four corner rows are shifted so that the corners
-- line up in the same bit, ANDed, and the set bits counted.
module Solution (Input, Forest (..), parse, part1, part2) where

import Control.DeepSeq (NFData (..))
import Data.Array (Array, bounds, listArray, (!))
import Data.Bits (bit, popCount, shiftL, shiftR, shift, (.&.), (.|.))
import Data.List (foldl')

data Forest = Forest {rows :: !(Array Int Integer), width :: !Int}

instance NFData Forest where
  rnf (Forest r w) = rnf r `seq` rnf w

type Input = Forest

parse :: String -> Input
parse text = Forest (listArray (0, length ls - 1) (map row ls)) (maximum (map length ls))
  where
    ls = words text
    row line = foldl' (.|.) 0 [bit c | (c, '#') <- zip [0 ..] line]

height :: Forest -> Int
height = (+ 1) . snd . bounds . rows

squares :: Forest -> Int -> Int -> Int
squares f dx dy = foldl' (+) 0 [count r | r <- [0 .. height f - 1 - dx - dy]]
  where
    rs = rows f
    -- shift by a negative amount moves left: bit c becomes column c - k of the row
    count r = popCount (rs ! r .&. (rs ! (r + dy) `shiftR` dx) .&. shift (rs ! (r + dx + dy)) (dy - dx) .&. (rs ! (r + dx) `shiftL` dy))

part1 :: Input -> String
part1 f = show (foldl' (+) 0 [squares f s 0 | s <- [1 .. min (height f) (width f) - 1]])

part2 :: Input -> String
part2 f = show (foldl' (+) 0 [squares f dx dy | dx <- [1 .. limit], dy <- [0 .. limit - dx]])
  where limit = min (height f) (width f) - 1
