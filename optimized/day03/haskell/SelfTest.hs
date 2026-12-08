-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Data.ByteString.Char8 as BS

import qualified Solution as S

grid :: String -> S.Input
grid = S.parse . BS.pack . map (\c -> if c == '/' then '\n' else c)

cases :: [(String, String, String)]
cases =
  [("part 1 " ++ m, show w, S.part1 (grid m)) | (m, w) <- p1]
    ++ [("part 2 " ++ m, show w, S.part2 (grid m)) | (m, w) <- p2]
    ++ [ ("full grid part 1", show (sum [(n - k) ^ (2 :: Int) | k <- [1 .. n - 1]]), S.part1 full)
       , ("full grid part 2", show (sum [(n - k) ^ (2 :: Int) * k | k <- [1 .. n - 1]]), S.part2 full) ]
  where
    n = 150 :: Int
    full = S.parse (BS.pack (unlines (replicate n (replicate n '#'))))
    p1 = [ ("#...#/...../...../...../#...#", 1 :: Int), (".#..#/...../...../.#..#/.....", 1), ("#..#/.##./.##./#..#", 2)
         , ("#...#../......./..#...#/......./#...#../......./..#...#", 2), ("#.#.#/...../#.#.#/...../#.#.#", 5)
         , ("#####/#####/#####/#####/#####", 30) ]
    p2 = [ ("#...#/...../...../...../#...#", 1 :: Int), (".#.../....#/...../#..../...#.", 1)
         , ("....#../......./#....../......./......#/......./..#....", 1)
         , ("#..#..#/......./......./#..#..#/......./......./#..#..#", 6)
         , ("..#..../....#../.#....#/...#.../#....#./..#..../....#..", 6), ("#.###/.##.#/##.##/.#.#./.##.#", 5)
         , ("#######/#######/#######/#######/#######/#######/#######", 196) ]

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
