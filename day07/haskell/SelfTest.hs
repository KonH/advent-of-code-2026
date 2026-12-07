-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import qualified Data.IntMap.Strict as IM
import qualified Data.Map.Strict as M
import System.Exit (exitFailure)

import qualified Solution as S

cases :: [(String, String, String)] -- (name, expected, actual)
cases =
  [ ("part 1 example", "10185,13797", S.part1 ex)
  , ("forward resolver cannot place X", "False", show (IM.member (S.ids back M.! "X") (S.resolve back)))
  , ("part 2 backwards", "3,8", S.part2 back)
  ]
  where
    ex = S.parse (unlines ["A is at 10606,13707", "B is +17,-161 from A", "C is -91,+60 from D", "E is at 10379,13888",
                           "G is +0,-0 from H", "SHOVEL is between F and C", "F is at 9960,13817", "D is between E and B"])
    back = S.parse (unlines ["M is between P and Q", "P is +2,+0 from Q", "M is at 5,5", "X is -1,+3 from Q",
                             "Z is between X and UNKNOWN"])

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
