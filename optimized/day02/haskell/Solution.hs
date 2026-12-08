{-# LANGUAGE BangPatterns #-}
-- | Day 2 (optimized set): the program stays a strict 'ByteString' of colour letters (no list, no boxing).
-- Part 1 uses cost(prev, cur) = cur - prev + 6 * [cur <= prev]: the differences telescope, so the answer is
-- last colour + 6 * #(non-increasing steps), one tight loop over the bytes with a 256-entry unboxed table.
-- Part 2 needs only the six colour counts ('B.count' is a C loop) and at most six greedy moves.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input, parse, part1, part2) where

import Data.Array.Base (unsafeAt)
import Data.Array.Unboxed (UArray, listArray)
import qualified Data.ByteString as B
import qualified Data.ByteString.Unsafe as BU
import Data.Word (Word8)

type Input = B.ByteString

palette :: B.ByteString
palette = B.pack (map (fromIntegral . fromEnum) "roygbv")

-- | letter -> colour index 0..5, 255 for anything else
codeOf :: UArray Word8 Word8
codeOf = listArray (0, 255) [maybe 255 fromIntegral (B.elemIndex b palette) | b <- [0 .. 255]]

parse :: B.ByteString -> Input
parse s
  | B.all (\b -> unsafeAt codeOf (fromIntegral b) /= 255) prog = prog
  | otherwise = error "unknown colour in program"
  where
    isSpace b = b == 10 || b == 13 || b == 32
    trimmed = B.dropWhileEnd isSpace s
    prog = if B.any isSpace trimmed then B.filter (not . isSpace) trimmed else trimmed

part1 :: Input -> String
part1 p
  | B.null p = "0"
  | otherwise = show (fromIntegral (code (n - 1)) + 6 * go 0 0 0)
  where
    !n = B.length p
    code i = unsafeAt codeOf (fromIntegral (BU.unsafeIndex p i))
    go :: Int -> Word8 -> Int -> Int
    go !i !prev !acc
      | i >= n = acc
      | otherwise = let c = code i in go (i + 1) c (if c <= prev then acc + 1 else acc)

part2 :: Input -> String
part2 p = show (greedy 0 0 counts0)
  where
    counts0 = [B.count (B.index palette k) p | k <- [0 .. 5]]
    -- standing on p the best instruction is p itself (a full lap); then p-1 (5), p-2 (4), ...
    greedy :: Int -> Int -> [Int] -> Int
    greedy !total !pos cs =
      let total' = total + 6 * (cs !! pos)
          cs' = set pos 0 cs
       in case [k | k <- [1 .. 5], cs' !! ((pos - k) `mod` 6) > 0] of
            [] -> total'
            (k : _) -> let c = (pos - k) `mod` 6 in greedy (total' + 6 - k) c (set c (cs' !! c - 1) cs')
    set i v xs = take i xs ++ v : drop (i + 1) xs
