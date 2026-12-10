-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Solution as S

cases :: [(String, String, String)]
cases =
  [ ("region costs", "[28,36,48]", show (map S.regionCost (S.parse example)))
  , ("part 1 example", "48384", S.part1 (S.parse example))
  , ("broadcast costs", "[21,16,34]", show (map S.broadcastCost (S.parse example)))
  , ("part 2 example", show (21 * 16 * 34 :: Int), S.part2 (S.parse example))
  ]

example :: String
example = unlines
  [ "###################"
  , "#@#...#@....#@....#"
  , "#.#.#.#.###.#.#####"
  , "#...#.#.#.#.#.#...#"
  , "#.#####.#.#.#.#.#.#"
  , "#....S#...#S#...#S#"
  , "###################"
  , ""
  , "#########################"
  , "#@..#.#@....#@..#.#@....#"
  , "#.###.#.#####.#.#.#####.#"
  , "#.....#.#...#.#.#.#.#...#"
  , "#####.#.#.###.###.#.#.###"
  , "#....S#....S#....S#....S#"
  , "#########################"
  , ""
  , "#########################"
  , "#@..#...#@....#.#@......#"
  , "#.#.#.#.#.#####.#.#.#####"
  , "#.#...#.#.#.....#.#.....#"
  , "#.#######.#.###.#.#####.#"
  , "#...#...#.#...#.#.#...#.#"
  , "#.#.#.###.###.#.#.###.#.#"
  , "#.#....S#.....#S#...#..S#"
  , "#########################"
  ]

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
