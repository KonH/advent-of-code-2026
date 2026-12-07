-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Solution as S

cases :: [(String, String, String)] -- (name, expected, actual)
cases =
  [("part 1 " ++ m, show w, S.part1 (grid m)) | (m, w) <- part1Examples]
    ++ [("part 2 " ++ m, show w, S.part2 (grid m)) | (m, w) <- part2Examples]
  where
    grid = S.parse . map (\c -> if c == '/' then '\n' else c)
    part1Examples =
      [ ("#...#/...../...../...../#...#", 1 :: Int), (".#..#/...../...../.#..#/.....", 1), ("#..#/.##./.##./#..#", 2)
      , ("#...#../......./..#...#/......./#...#../......./..#...#", 2), ("#.#.#/...../#.#.#/...../#.#.#", 5)
      , ("#####/#####/#####/#####/#####", 30) ]
    part2Examples =
      [ (".#.../....#/...../#..../...#.", 1 :: Int), ("....#../......./#....../......./......#/......./..#....", 1)
      , ("#..#..#/......./......./#..#..#/......./......./#..#..#", 6)
      , ("..#..../....#../.#....#/...#.../#....#./..#..../....#..", 6), ("#.###/.##.#/##.##/.#.#./.##.#", 5)
      , ("#######/#######/#######/#######/#######/#######/#######", 196) ]

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
