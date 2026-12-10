-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Data.ByteString.Char8 as BS

import qualified Solution as S

example :: String
example =
  unlines
    [ "###################", "#@#...#@....#@....#", "#.#.#.#.###.#.#####", "#...#.#.#.#.#.#...#"
    , "#.#####.#.#.#.#.#.#", "#....S#...#S#...#S#", "###################", ""
    , "#########################", "#@..#.#@....#@..#.#@....#", "#.###.#.#####.#.#.#####.#"
    , "#.....#.#...#.#.#.#.#...#", "#####.#.#.###.###.#.#.###", "#....S#....S#....S#....S#"
    , "#########################", ""
    , "#########################", "#@..#...#@....#.#@......#", "#.#.#.#.#.#####.#.#.#####"
    , "#.#...#.#.#.....#.#.....#", "#.#######.#.###.#.#####.#", "#...#...#.#...#.#.#...#.#"
    , "#.#.#.###.###.#.#.###.#.#", "#.#....S#.....#S#...#..S#", "#########################" ]

cases :: [(String, String, String)]
cases =
  [ ("region costs", "[28,36,48]", show (map S.regionCost regions))
  , ("part 1 example", "48384", S.part1 regions)
  , ("broadcast costs", "[21,16,34]", show (map S.broadcastCost regions))
  , ("part 2 example", show (21 * 16 * 34 :: Int), S.part2 regions)
  , ("shared maze uses the general path", "2", S.part1 (S.parse (BS.pack "######\n#@.@S#\n#S####\n######\n")))
  ]
  where
    regions = S.parse (BS.pack example)

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
