-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Data.ByteString.Char8 as BS

import qualified Solution as S

cases :: [(String, String, String)]
cases =
  [ ("part 1 Example1", "290521", S.part1 (S.parse (BS.pack "...#..\n......\nF...F.\nL..7..\n......\n...#..\n"))),
  ("part 2 Example1", "662985", S.part2 (S.parse (BS.pack "...#..\n......\nF...F.\nL..7..\n......\n...#..\n"))),
  ("part 1 Example2", "50104", S.part1 (S.parse (BS.pack "F-7\n|#|\nL-J\n"))),
  ("part 2 Example2", "50104", S.part2 (S.parse (BS.pack "F-7\n|#|\nL-J\n"))),
  ("part 1 Example3", "1853455", S.part1 (S.parse (BS.pack "..........\n.|.F..|...\n..|....-..\n...L.F-..J\nL...#...-.\n.....-...|\n..7#L..|..\n|.........\n..||..-.-.\n..........\n"))),
  ("part 2 Example3", "2663193", S.part2 (S.parse (BS.pack "..........\n.|.F..|...\n..|....-..\n...L.F-..J\nL...#...-.\n.....-...|\n..7#L..|..\n|.........\n..||..-.-.\n..........\n"))),
  ("part 1 Example3 CRLF", "1853455", S.part1 (S.parse (BS.pack "..........\r\n.|.F..|...\r\n..|....-..\r\n...L.F-..J\r\nL...#...-.\r\n.....-...|\r\n..7#L..|..\r\n|.........\r\n..||..-.-.\r\n..........\r\n"))),
  ("part 2 Example3 CRLF", "2663193", S.part2 (S.parse (BS.pack "..........\r\n.|.F..|...\r\n..|....-..\r\n...L.F-..J\r\nL...#...-.\r\n.....-...|\r\n..7#L..|..\r\n|.........\r\n..||..-.-.\r\n..........\r\n"))),
  ("part 1 Example2 no final newline", "50104", S.part1 (S.parse (BS.pack "F-7\n|#|\nL-J"))),
  ("part 2 Example2 no final newline", "50104", S.part2 (S.parse (BS.pack "F-7\n|#|\nL-J")))
  ]

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
