-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Data.ByteString.Char8 as BS

import qualified Solution as S

cases :: [(String, String, String)]
cases =
  [("part 1 " ++ show p, show w, S.part1 (S.parse (BS.pack p))) | (p, w) <- part1Cases]
    ++ [("part 2 " ++ show p, show w, S.part2 (S.parse (BS.pack p))) | (p, w) <- part2Cases]
    ++ [("long program", show longWant, S.part1 (S.parse (BS.pack longProg)))]
  where
    part1Cases = [("obbvb", 16 :: Int), ("roygbv", 11), ("vbgyor", 30), ("vvvvvv", 35), ("ob b\nvb\n", 16)]
    part2Cases = [("rybryb", 32 :: Int), ("vrvbvg", 33), ("groovyyoyo", 55), ("roygbvroygbvroygbv", 103)]
    codes = [(i * 7 + i `div` 3) `mod` 6 | i <- [0 .. 999 :: Int]]
    longProg = map ("roygbv" !!) codes
    longWant = sum [let d = (c - p) `mod` 6 in if d == 0 then 6 else d | (p, c) <- zip (0 : codes) codes]

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
