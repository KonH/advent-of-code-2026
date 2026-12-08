-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Data.ByteString.Char8 as BS

import qualified Solution as S

example, example2 :: String
example = "rgbrgbrgbr\n?rv\no??v???y\n??bg?v??\n??b?????\n???\n"
example2 = "rro??\n?g\n?g???\n??r?????\n??g?\n??\nyy?v?o\n???v\nb?g??\n?y??v?or\n????r?o\n??\n?????\n?r??v?r\n"

brute :: String -> Int
brute t = case [p | p <- [1 .. n - 1], ok p] of
  (p : _) -> p
  [] -> max n 1
  where
    n = length t
    ok p = and [a == '?' || b == '?' || a == b | i <- [0 .. n - 1], j <- [i + p, i + 2 * p .. n - 1], let a = t !! i, let b = t !! j]

-- deterministic pseudo-random barcodes (LCG), part 1 style (short) and part 2 style (long)
randoms :: [Int]
randoms = drop 1 (iterate (\s -> (s * 1103515245 + 12345) `mod` 2147483648) 42)

barcode :: Int -> Int -> Int -> Int -> String
barcode seed n period qPct = take n [pick i r | (i, r) <- zip [0 ..] (drop 1000 (chunks (drop seed randoms)))]
  where
    base = [colours !! (r `mod` 6) | r <- take period (drop (seed * 7) randoms)]
    colours = "roygbv"
    chunks xs = let (a, rest) = splitAt 3 xs in a : chunks rest
    pick i [a, b, c]
      | a `mod` 100 < qPct = '?'
      | b `mod` 100 < 2 = colours !! (c `mod` 6)
      | otherwise = base !! (i `mod` period)
    pick _ _ = '?'

cases :: [(String, String, String)]
cases =
  [ ("lines", "[3,2,5,4,1,1]", show [read (S.part1 (S.parse (BS.pack (l ++ "\n")))) :: Int | l <- lines example])
  , ("part 1 example", "16", S.part1 (S.parse (BS.pack example)))
  , ("part 2 example", "16", S.part2 (S.parse (BS.pack example2)))
  , ("hidden conflict", "3", S.part1 (S.parse (BS.pack "r?b\n")))
  , ("random short lines", show (sum (map brute shorts)), S.part1 (S.parse (BS.pack (unlines shorts))))
  ]
    ++ [("random long " ++ show k, show (brute t), S.part2 (S.parse (BS.pack t))) | (k, t) <- zip [0 :: Int ..] longs]
  where
    shorts = [barcode s (1 + s `mod` 12) (1 + s `mod` 6) 50 | s <- [1 .. 200]]
    longs = [barcode s (50 + (s * 37) `mod` 250) (1 + (s * 13) `mod` 120) 80 | s <- [1 .. 30]]

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
