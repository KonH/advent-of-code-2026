-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Solution as S

cases :: [(String, String, String)]
cases =
  [ ("acc + -3 from 11", "8", show (S.run (S.parse "acc = acc + -3") 11))
  , ("93 - acc from 8", "85", show (S.run (S.parse "acc = 93 - acc") 8))
  , ("condition true", "100", show (S.run (S.parse "acc = acc + 10 if acc < 100") 90))
  , ("condition false", "100", show (S.run (S.parse "acc = acc + 10 if acc < 100") 100))
  , ("part 1 example", "3545", S.part1 (S.parse example))
  , ("part 2 example", "40", S.part2 (S.parse example))
  , ("part 2 example locations", listed, unwords' [v | (lo, hi) <- S.preimages (S.parse example) 2026, v <- [lo .. hi]])
  , ("part 2 example brute force", "40", show (length [a | a <- [-100000 .. 100000], S.run (S.parse example) a == 2026]))
  ]

unwords' :: [Int] -> String
unwords' = foldr1 (\a b -> a ++ ", " ++ b) . map show

listed :: String
listed =
  "412, 415, 416, 421, 422, 423, 424, 429, 430, 433, 438, 441, 442, 447, "
    ++ "448, 449, 450, 455, 456, 459, 460, 463, 464, 469, 470, 471, 472, 477, "
    ++ "478, 481, 486, 489, 490, 495, 496, 497, 498, 503, 504, 507"

example :: String
example = unlines
  [ "acc = acc + 48 if acc < 460"
  , "acc = 1538 - acc"
  , "acc = 2109 - acc if acc > 1055"
  , "acc = acc + 513"
  , "acc = acc + -8 if acc > 1554"
  , "acc = 3937 - acc"
  , "acc = 4773 - acc if acc > 2385"
  , "acc = acc + 1 if acc > 2380"
  , "acc = 4765 - acc if acc < 2382"
  , "acc = acc + -1 if acc < 2384"
  , "acc = 4769 - acc if acc < 2385"
  , "acc = acc + -359"
  ]

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
