{-# LANGUAGE DeriveAnyClass #-}
{-# LANGUAGE DeriveGeneric #-}
-- | Day 5: a breadth-first search over displayed values; every button is a function value -> value.
module Solution (Input, Button (..), parse, part1, part2, reachable) where

import Control.DeepSeq (NFData)
import qualified Data.IntSet as IS
import Data.List (isPrefixOf, stripPrefix)
import GHC.Generics (Generic)
import Numeric (showOct)

data Button
  = Append !Int !Int -- operand, 10 ^ digits
  | Multiply !Int
  | Divide !Int
  | Replace String String
  | Octal
  | Backspace
  deriving (Show, Generic, NFData)

type Input = [Button]

screenLimit :: Int
screenLimit = 9999

press :: Button -> Int -> Int
press (Append a _) 0 = a
press (Append a scale) v = v * scale + a
press (Multiply a) v = v * a
press (Divide a) v = v `div` a
press (Replace from to) v = case replaceAll (show v) of
  "" -> 0
  s -> read s
  where
    replaceAll [] = []
    replaceAll s@(c : cs)
      | from `isPrefixOf` s = to ++ replaceAll (drop (length from) s)
      | otherwise = c : replaceAll cs
press Octal v = read (showOct v "")
press Backspace v = v `div` 10

button :: String -> Button
button "oct" = Octal
button "bksp" = Backspace
button ('*' : a) = Multiply (read a)
button ('/' : a) = Divide (read a)
button s = case break (== '-') s of
  (from, rest) | Just to <- stripPrefix "->" rest -> Replace from to
  _ -> Append (read s) (10 ^ length s)

-- | Buttons are written like "[6] [*8] [/3] [1->9] [oct] [bksp]".
parse :: String -> Input
parse text = case dropWhile (/= '[') text of
  [] -> []
  (_ : rest) -> let (b, rest') = break (== ']') rest in button b : parse rest'

-- | Values reachable with at most @presses@ presses (layered BFS; a value is expanded once, at its first layer).
reachable :: Input -> Int -> IS.IntSet
reachable buttons = go (IS.singleton 0) [0]
  where
    go seen _ 0 = seen
    go seen frontier k =
      let new = IS.fromList [press b v | v <- frontier, b <- buttons] `IS.difference` seen
       in go (IS.union seen new) (IS.toList new) (k - 1 :: Int)

-- | Values the four-digit screen can show after any number of presses (graph search over 0..9999).
reachableOnScreen :: Input -> IS.IntSet
reachableOnScreen buttons = go (IS.singleton 0) [0]
  where
    go seen [] = seen
    go seen (v : stack) =
      let next = [w | b <- buttons, let w = press b v, w <= screenLimit, not (IS.member w seen)]
          seen' = foldr IS.insert seen next
       in go seen' (IS.toList (IS.fromList next) ++ stack)

part1 :: Input -> String
part1 b = show (sum (IS.toList (reachable b 3)))

part2 :: Input -> String
part2 = show . sum . IS.toList . reachableOnScreen
