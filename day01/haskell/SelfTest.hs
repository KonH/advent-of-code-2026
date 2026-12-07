-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Solution as S

cases :: [(String, String, String)] -- (name, expected, actual)
cases =
  [ ("part 1 example", "186276", S.part1 ex)
  , ("part 2 example", "193050", S.part2 ex)
  ]
  where ex = S.parse "57 57 55 57 76 78 57 45 43 78 43 76 43 78 57 45 57 76 43 43 76"

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
