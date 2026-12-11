{-# LANGUAGE BangPatterns #-}
-- | Day 11: Sprawling Warehouse. The input is a straight-line program for a one-register machine.
--
-- Part 1: run the program once with acc = 2026 and report the final accumulator.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input, Instruction (..), Interval, parse, run, preimages, part1, part2) where

import Control.DeepSeq (NFData (..))
import Data.List (foldl', sort)

item :: Int
item = 2026

-- | Optional condition attached to an instruction.
data Cond = Always | Less | Greater
  deriving (Eq, Show)

-- | One line: @acc = acc + X@ or @acc = X - acc@, run only if the condition holds.
data Instruction = Instruction
  { reflect :: !Bool
  , operand :: !Int
  , cond    :: !Cond
  , bound   :: !Int
  }

instance NFData Cond where
  rnf c = c `seq` ()

instance NFData Instruction where
  rnf (Instruction r x c y) = r `seq` x `seq` rnf c `seq` y `seq` ()

type Input = [Instruction]

parse :: String -> Input
parse = map parseLine . filter (not . null) . map words . lines
  where
    -- acc = acc + X [if acc < Y]   or   acc = X - acc [if acc < Y]
    parseLine t =
      let refl = t !! 2 /= "acc"
          x = read (if refl then t !! 2 else t !! 4)
          (c, y)
            | length t > 5 = (if t !! (length t - 2) == "<" then Less else Greater, read (last t))
            | otherwise = (Always, 0)
       in Instruction refl x c y

-- | Closed integer interval; 'negInf' / 'posInf' stand for unbounded ends.
type Interval = (Int, Int)

negInf, posInf :: Int
negInf = minBound `div` 4
posInf = maxBound `div` 4

intersect :: Interval -> Interval -> Maybe Interval
intersect (aLo, aHi) (bLo, bHi)
  | lo <= hi = Just (lo, hi)
  | otherwise = Nothing
  where
    lo = max aLo bLo
    hi = min aHi bHi

-- | Maps an interval through the instruction's operation; 'True' selects a - X instead of a + X.
mapThrough :: Instruction -> Bool -> Interval -> Interval
mapThrough ins inverse (lo, hi)
  | reflect ins = (operand ins - hi, operand ins - lo)
  | inverse = (lo - operand ins, hi - operand ins)
  | otherwise = (lo + operand ins, hi + operand ins)

-- | Sorts intervals and merges overlapping or adjacent ones.
normalize :: [Interval] -> [Interval]
normalize = go . sort
  where
    go ((aLo, aHi) : (bLo, bHi) : rest)
      | bLo <= aHi + 1 = go ((aLo, max aHi bHi) : rest)
      | otherwise = (aLo, aHi) : go ((bLo, bHi) : rest)
    go xs = xs

applies :: Instruction -> Int -> Bool
applies ins acc = case cond ins of
  Always -> True
  Less -> acc < bound ins
  Greater -> acc > bound ins

apply :: Instruction -> Int -> Int
apply ins acc
  | reflect ins = operand ins - acc
  | otherwise = acc + operand ins

-- | Runs the whole program on one starting accumulator value.
run :: Input -> Int -> Int
run program start = foldl' step start program
  where
    step !acc ins
      | applies ins acc = apply ins acc
      | otherwise = acc

part1 :: Input -> String
part1 program = show (run program item)

-- | All inputs whose program output is the target, as sorted disjoint intervals.
preimages :: Input -> Int -> [Interval]
preimages program target = foldl' step [(target, target)] (reverse program)
  where
    step set ins = normalize (concatMap (back ins) set)
    back ins iv
      | cond ins == Always = [mapThrough ins True iv]
      | otherwise =
          maybeToListSafe (intersect (mapThrough ins True iv) taken)
            ++ maybeToListSafe (intersect iv skipped)
      where
        (taken, skipped)
          | cond ins == Less = ((negInf, bound ins - 1), (bound ins, posInf))
          | otherwise = ((bound ins + 1, posInf), (negInf, bound ins))
    maybeToListSafe Nothing = []
    maybeToListSafe (Just iv) = [iv]

-- | Counts all integer location IDs that produce item number 2026.
part2 :: Input -> String
part2 program = show (sum [hi - lo + 1 | (lo, hi) <- preimages program item])
