{-# LANGUAGE DeriveGeneric, DeriveAnyClass #-}
-- | Day 8 solution: every appended letter is a copy of an earlier one (step k writes positions k..2k-1 in
-- reverse), so the letter at any position is found by following the copies back into the seed.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input (..), parse, part1, part2, letterAt, password, extend) where

import Control.DeepSeq (NFData)
import Data.Array (Array, listArray, (!))
import Data.Char (isSpace)
import qualified Data.Map.Strict as M
import GHC.Generics (Generic)

-- | The seed (as a 1-based array), its length, and the 1-based position / length of the password.
data Input = Input
  { seed :: !(Array Int Char)
  , seedLength :: !Int
  , start :: !Int
  , len :: !Int
  }
  deriving (Show, Eq, Generic, NFData)

-- | Lines @Seed: abcde@, @Password start: 60@, @Password length: 8@ (any order).
parse :: String -> Input
parse text = Input (listArray (1, length s) s) (length s) (read (field "Password start")) (read (field "Password length"))
  where
    fields = M.fromList [(trim k, trim v) | line <- lines text, (k, ':' : v) <- [break (== ':') line]]
    field k = fields M.! k
    s = field "Seed"
    trim = reverse . dropWhile isSpace . reverse . dropWhile isSpace

-- | 1 + 2 + ... + k: how many letters steps 1..k have appended.
triangle :: Int -> Int
triangle k = k * (k + 1) `div` 2

-- | Smallest k with triangle k >= n (floating-point estimate, corrected exactly).
step :: Int -> Int
step n = down (up (floor (sqrt (2 * fromIntegral n :: Double))))
  where
    up k = if triangle k < n then up (k + 1) else k
    down k = if k > 1 && triangle (k - 1) >= n then down (k - 1) else k

-- | Letter at 1-based position p of the extended string.
letterAt :: Input -> Int -> Char
letterAt inp = go
  where
    go p
      | p <= seedLength inp = seed inp ! p
      | otherwise =
          let n = p - seedLength inp -- index among all appended letters (1-based)
              k = step n -- the step that appended it
              j = n - triangle (k - 1) - 1 -- offset inside step k's block (0-based)
           in go (2 * k - 1 - j)

password :: Input -> Int -> Int -> String
password inp from count = map (letterAt inp) [from .. from + count - 1]

-- | The extended string after the given number of steps (brute force, for the self-test).
extend :: String -> Int -> String
extend s0 steps = foldl grow s0 [1 .. steps]
  where
    grow s n = s ++ reverse (take n (drop (n - 1) s))

part1 :: Input -> String
part1 inp = password inp (start inp) (len inp)

-- | Part 2 moves the password start forward by 10^14 letters.
part2Offset :: Int
part2Offset = 100000000000000

part2 :: Input -> String
part2 inp = password inp (start inp + part2Offset) (len inp)
