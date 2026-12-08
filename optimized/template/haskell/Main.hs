{-# OPTIONS_GHC -fno-full-laziness -fno-cse #-}
-- Advent of Code 2026, day __D__ (optimized set).
--   day__DD__ <input>             print both answers
--   day__DD__ <input> --bench N   also print median in-process timings over N iterations
--                                (stops early after 10 s, but runs at least 5 iterations)
--   day__DD__ --self-test         run the puzzle examples
-- -fno-full-laziness / -fno-cse keep GHC from sharing the (pure, identical) work between bench iterations.
-- Same harness and timing protocol as the baseline; the input is read as a strict ByteString.
module Main (main) where

import Control.DeepSeq (force)
import qualified Data.ByteString.Char8 as BS
import Control.Exception (evaluate)
import Data.List (sort)
import Data.Word (Word64)
import GHC.Clock (getMonotonicTimeNSec)
import System.Environment (getArgs)
import System.Exit (exitWith, ExitCode (..))
import System.IO (hPutStrLn, stderr)

import qualified SelfTest
import qualified Solution as S

main :: IO ()
main = do
  args <- getArgs
  case args of
    ["--self-test"] -> SelfTest.run
    (file : rest) -> do
      text <- BS.readFile file
      let input = S.parse text
      putStrLn ("part1: " ++ S.part1 input)
      putStrLn ("part2: " ++ S.part2 input)
      case rest of
        ["--bench", n] -> bench text (read n)
        _ -> pure ()
    _ -> hPutStrLn stderr "usage: day__DD__ <input> [--bench N] | --self-test" >> exitWith (ExitFailure 2)

budget :: Word64
budget = 10 * 1000 * 1000 * 1000

bench :: BS.ByteString -> Int -> IO ()
bench text n = do
  start <- getMonotonicTimeNSec
  let go :: Int -> [(Word64, Word64, Word64)] -> IO [(Word64, Word64, Word64)]
      go i acc = do
        now <- getMonotonicTimeNSec
        if i >= n || (i >= 5 && now - start > budget)
          then pure acc
          else do
            t0 <- getMonotonicTimeNSec
            input <- evaluate (force (S.parse text))
            t1 <- getMonotonicTimeNSec
            _ <- evaluate (force (S.part1 input))
            t2 <- getMonotonicTimeNSec
            _ <- evaluate (force (S.part2 input))
            t3 <- getMonotonicTimeNSec
            go (i + 1) ((t1 - t0, t2 - t1, t3 - t2) : acc)
  samples <- go 0 []
  let med xs = sort xs !! (length xs `div` 2)
      (ps, as, bs) = unzip3 samples
  putStrLn ("bench iters=" ++ show (length samples) ++ " parse_ns=" ++ show (med ps) ++ " part1_ns=" ++ show (med as)
            ++ " part2_ns=" ++ show (med bs) ++ " sink=0")
