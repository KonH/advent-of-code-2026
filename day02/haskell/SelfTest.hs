-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Solution as S

cases :: [(String, String, String)] -- (name, expected, actual)
cases =
  [("part 1 " ++ p, show w, S.part1 (S.parse p)) | (p, w) <- [("obbvb", 16 :: Int), ("roygbv", 11), ("vbgyor", 30), ("vvvvvv", 35)]]
    ++ [("part 2 " ++ p, show w, S.part2 (S.parse p)) | (p, w) <- [("rybryb", 32 :: Int), ("vrvbvg", 33), ("groovyyoyo", 55), ("roygbvroygbvroygbv", 103)]]

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
