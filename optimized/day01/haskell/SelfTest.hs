-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Data.ByteString.Char8 as BS

import qualified Solution as S

example :: String
example = "57\n57\n55\n57\n76\n78\n57\n45\n43\n78\n43\n76\n43\n78\n57\n45\n57\n76\n43\n43\n76\n"

fixed :: String -- the same example with 3-digit IDs (fast path)
fixed = concatMap (\w -> w ++ "0\n") (words example)

cases :: [(String, String, String)]
cases =
  [ ("part 1 example", "186276", S.part1 (S.parse (BS.pack example)))
  , ("part 2 example", "193050", S.part2 (S.parse (BS.pack example)))
  , ("part 1 one line", "186276", S.part1 (S.parse (BS.pack (unwords (words example)))))
  , ("part 1 fixed width", show (186276 * 1000 :: Int), S.part1 (S.parse (BS.pack fixed)))
  , ("part 2 fixed width", show (193050 * 1000 :: Int), S.part2 (S.parse (BS.pack fixed)))
  , ("part 2 large ids", show (9 * 5000 * 70000 :: Int), S.part2 (S.parse (BS.pack "5000 5000 70000 70000 70000 3 3 3 3 9 9")))
  , ("ties with third", "6", S.part1 (S.parse (BS.pack "1 1 1 2 2 3 3 4 4 5")))
  ]

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
