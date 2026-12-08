{-# LANGUAGE BangPatterns #-}
-- | Day 5 (optimized set). Buttons are integer arithmetic (no 'show' / 'read'): append = v * 10^k + A, octal and
-- digit replacement by digit arithmetic (replace = v + (to - from) * sum of 10^i over the matching positions).
-- Part 1 (depth 3) uses an IntSet. Part 2 is a BFS over the 10 000 screen values in 'ST' with an unboxed "seen"
-- array and an unboxed queue; refused presses (> 9999) are mapped to an always-seen slot 10000, so the insertion
-- is branch-light.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input, Button (..), buttons, parse, part1, part2, press, reachable) where

import Control.DeepSeq (NFData (..))
import Control.Monad.ST (ST, runST)
import Data.Array.Base (unsafeRead, unsafeWrite)
import Data.Array.ST (STUArray, newArray)
import qualified Data.ByteString.Char8 as BS
import qualified Data.IntSet as IS
import Data.List (isPrefixOf, stripPrefix)

data Button
  = Append !Int !Int -- operand, 10 ^ digits
  | Multiply !Int
  | Divide !Int
  | Replace !Int !Int -- single digits
  | ReplaceString String String
  | Octal
  | Backspace
  deriving (Show)

newtype Input = Input [Button]

buttons :: Input -> [Button]
buttons (Input bs) = bs

instance NFData Input where
  rnf (Input bs) = foldr seq () bs

limit, refused :: Int
limit = 9999
refused = 10000

press :: Button -> Int -> Int
press (Append a _) 0 = a
press (Append a scale) v = v * scale + a
press (Multiply a) v = v * a
press (Divide a) v = v `quot` a
press (Replace from to) 0 = if from == 0 then to else 0
press (Replace from to) v = v + (to - from) * go v 1 0
  where
    go :: Int -> Int -> Int -> Int
    go 0 _ !acc = acc
    go x place acc = go (x `quot` 10) (place * 10) (if x `rem` 10 == from then acc + place else acc)
press (ReplaceString from to) v = case rep (show v) of
  "" -> 0
  s -> read s
  where
    rep [] = []
    rep s@(c : cs)
      | from `isPrefixOf` s = to ++ rep (drop (length from) s)
      | otherwise = c : rep cs
press Octal v = go v 1 0
  where
    go :: Int -> Int -> Int -> Int
    go 0 _ !acc = acc
    go x place acc = go (x `quot` 8) (place * 10) (acc + (x `rem` 8) * place)
press Backspace v = v `quot` 10

button :: String -> Button
button "oct" = Octal
button "bksp" = Backspace
button ('*' : a) = Multiply (read a)
button ('/' : a) = Divide (read a)
button s = case break (== '-') s of
  ([f], rest) | Just [t] <- stripPrefix "->" rest -> Replace (fromEnum f - 48) (fromEnum t - 48)
  (from, rest) | Just to <- stripPrefix "->" rest -> ReplaceString from to
  _ -> Append (read s) (10 ^ length s)

parse :: BS.ByteString -> Input
parse = Input . go . BS.unpack
  where
    go text = case dropWhile (/= '[') text of
      [] -> []
      (_ : rest) -> let (b, rest') = break (== ']') rest in button b : go rest'

reachable :: Input -> Int -> IS.IntSet
reachable (Input bs) = go (IS.singleton 0) [0]
  where
    go seen _ 0 = seen
    go seen frontier k =
      let (seen', next) = foldl step (seen, []) [press b v | v <- frontier, b <- bs]
          step (!s, ns) w = if IS.member w s then (s, ns) else (IS.insert w s, w : ns)
       in go seen' next (k - 1 :: Int)

part1 :: Input -> String
part1 i = show (IS.foldl' (+) 0 (reachable i 3))

part2 :: Input -> String
part2 (Input bs) = show total
  where
    total = runST $ do
      seen <- newArray (0, refused) False :: ST s (STUArray s Int Bool)
      queue <- newArray (0, refused) 0 :: ST s (STUArray s Int Int)
      unsafeWrite seen 0 True
      unsafeWrite seen refused True
      let clamp w = if w > limit || w < 0 then refused else w
          loop !hd !tl !acc
            | hd >= tl = pure acc
            | otherwise = do
                v <- unsafeRead queue hd
                let pushAll !t [] = pure t
                    pushAll !t (b : bs) = do
                      let w = clamp (press b v)
                      s <- unsafeRead seen w
                      if s
                        then pushAll t bs
                        else unsafeWrite seen w True >> unsafeWrite queue t w >> pushAll (t + 1) bs
                tl' <- pushAll tl bs
                loop (hd + 1) tl' (acc + v)
      loop 0 1 0
