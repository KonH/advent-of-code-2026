-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Solution as S

cases :: [(String, String, String)] -- (name, expected, actual)
cases =
  [ ("part 1 example", "6", S.part1 ex)
  , ("part 2 example", "(12,22)", show (S.place ex [(1, 11, 20), (2, 10, 22), (3, 12, 20)] 7))
  ]
  where ex = S.parse "7-8\n6-9,8\n1-4,6\n5-7,6,2\n9-2,4\n3-1\n8-3\n"

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
