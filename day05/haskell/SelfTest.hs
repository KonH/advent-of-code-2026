-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Data.IntSet as IS
import qualified Solution as S

cases :: [(String, String, String)] -- (name, expected, actual)
cases =
  [ ("part 1 count", "22", show (IS.size (S.reachable ex 3)))
  , ("part 1 example", "4268", S.part1 ex)
  , ("part 2 example", "35332647", S.part2 ex)
  ]
  where ex = S.parse "[9] [*9] [/2] [1->9] [oct] [bksp]\n"

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
