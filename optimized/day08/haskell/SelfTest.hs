-- | Puzzle examples and brute-force comparisons, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import qualified Data.ByteString.Char8 as BS
import System.Exit (exitFailure)

import qualified Solution as S

example :: String
example = unlines ["Seed: abcde", "Password start: 60", "Password length: 8"]

-- | A small deterministic LCG for the random comparisons.
randoms :: Int -> [Int]
randoms s = drop 1 (iterate (\x -> (x * 6364136223846793005 + 1442695040888963407) `mod` (2 ^ (62 :: Int))) s)

randomCases :: [(String, String, String)]
randomCases = take 300 (go (randoms 8))
  where
    go (a : b : c : rest) =
      let seedLen = 2 + (a `div` 7) `mod` 15
          (ls, rest') = splitAt seedLen rest
          sd = [toEnum (fromEnum 'a' + (x `div` 11) `mod` 26) | x <- ls]
          full = S.extend sd 120
          n = (b `div` 13) `mod` 200
          s = 1 + (c `div` 17) `mod` (length full - n)
       in ("range " ++ sd ++ " " ++ show s ++ " " ++ show n, take n (drop (s - 1) full), S.password (BS.pack sd) s n) : go rest'
    go _ = []

longCases :: [(String, String, String)]
longCases = [("long seed " ++ show s, take 40 (drop (s - 1) full), S.password (BS.pack sd) s 40) | s <- [1, 38 .. length full - 41]]
  where
    sd = [toEnum (fromEnum 'a' + (x `div` 11) `mod` 26) | x <- take 300 (randoms 9)]
    full = S.extend sd 60

cases :: [(String, String, String)] -- (name, expected, actual)
cases =
  [ ("parse", "(\"abcde\",60,8)", show (BS.unpack (S.seed ex), S.start ex, S.len ex))
  , ("step 4 string", "abcdeacbedccaed", S.extend "abcde" 4)
  , ("part 1 example", "dceacbed", S.part1 ex)
  , ("part 2 example", "edebcaac", S.part2 ex)
  , ("whole string", built, S.password (BS.pack "xyzzyq") 1 (length built))
  ]
    ++ randomCases
    ++ longCases
  where
    ex = S.parse (BS.pack example)
    built = S.extend "xyzzyq" 200

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
