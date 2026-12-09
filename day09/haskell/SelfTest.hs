-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Solution as S

cases :: [(String, String, String)]
cases =
  [ ("part 1 Example1", "290521", S.part1 (S.parse ex1)),
  ("part 2 Example1", "662985", S.part2 (S.parse ex1)),
  ("part 1 Example2", "50104", S.part1 (S.parse ex2)),
  ("part 2 Example2", "50104", S.part2 (S.parse ex2)),
  ("part 1 Example3", "1853455", S.part1 (S.parse ex3)),
  ("part 2 Example3", "2663193", S.part2 (S.parse ex3))
  ]

ex1 :: String
ex1 = "...#..\n......\nF...F.\nL..7..\n......\n...#..\n"

ex2 :: String
ex2 = "F-7\n|#|\nL-J\n"

ex3 :: String
ex3 = "..........\n.|.F..|...\n..|....-..\n...L.F-..J\nL...#...-.\n.....-...|\n..7#L..|..\n|.........\n..||..-.-.\n..........\n"

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
