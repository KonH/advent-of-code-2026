-- | Puzzle examples, runnable from the binary via --self-test, plus random programs compared against brute force and
-- the baseline's general sort-and-merge algorithm.
module SelfTest (run) where

import Control.Monad (unless)
import Data.Bits (shiftL, shiftR, xor)
import qualified Data.ByteString.Char8 as BS
import Data.Word (Word64)
import System.Exit (exitFailure)

import qualified Solution as S

cases :: [(String, String, String)]
cases =
  [ ("acc + -3 from 11", "8", show (S.run (parse' "acc = acc + -3") 11))
  , ("93 - acc from 8", "85", show (S.run (parse' "acc = 93 - acc") 8))
  , ("condition true", "100", show (S.run (parse' "acc = acc + 10 if acc < 100") 90))
  , ("condition false", "100", show (S.run (parse' "acc = acc + 10 if acc < 100") 100))
  , ("part 1 example", "3545", S.part1 ex)
  , ("part 2 example", "40", S.part2 ex)
  , ("part 2 example locations", listed, joined [v | (lo, hi) <- S.preimages ex 2026, v <- [lo .. hi]])
  , ("part 2 example brute force", "40", show (length [a | a <- [-100000 .. 100000], S.run ex a == 2026]))
  , ("unusual spacing", "40", S.part2 (S.parse (BS.pack (replaceAcc example))))
  ]
    ++ randomCases
  where
    ex = S.parse (BS.pack example)

parse' :: String -> S.Input
parse' = S.parse . BS.pack

joined :: [Int] -> String
joined = foldr1 (\a b -> a ++ ", " ++ b) . map show

replaceAcc :: String -> String
replaceAcc [] = []
replaceAcc ('=' : r) = " =  " ++ replaceAcc r
replaceAcc (c : r) = c : replaceAcc r

listed :: String
listed =
  "412, 415, 416, 421, 422, 423, 424, 429, 430, 433, 438, 441, 442, 447, "
    ++ "448, 449, 450, 455, 456, 459, 460, 463, 464, 469, 470, 471, 472, 477, "
    ++ "478, 481, 486, 489, 490, 495, 496, 497, 498, 503, 504, 507"

example :: String
example = unlines
  [ "acc = acc + 48 if acc < 460"
  , "acc = 1538 - acc"
  , "acc = 2109 - acc if acc > 1055"
  , "acc = acc + 513"
  , "acc = acc + -8 if acc > 1554"
  , "acc = 3937 - acc"
  , "acc = 4773 - acc if acc > 2385"
  , "acc = acc + 1 if acc > 2380"
  , "acc = 4765 - acc if acc < 2382"
  , "acc = acc + -1 if acc < 2384"
  , "acc = 4769 - acc if acc < 2385"
  , "acc = acc + -359"
  ]

-- | xorshift64 stream
randoms :: Word64 -> [Word64]
randoms = drop 1 . iterate (\x0 -> let x1 = x0 `xor` (x0 `shiftL` 13); x2 = x1 `xor` (x1 `shiftR` 7) in x2 `xor` (x2 `shiftL` 17))

-- | Random programs of 1..14 lines; every candidate start in a window is run forward and compared with part 2.
randomCases :: [(String, String, String)]
randomCases = [("random program " ++ show i, show want, S.part2 inp) | (i, (txt, want)) <- zip [1 :: Int ..] progs, let inp = S.parse (BS.pack txt)]
  where
    progs = take 80 (go (randoms 88172645463325252))
    go rs =
      let (n0 : sc0 : rest0) = rs
          n = 1 + fromIntegral (n0 `mod` 14) :: Int
          scale = [3, 7, 40, 300] !! fromIntegral (sc0 `mod` 4) :: Int
          (ls, rest) = lines' n scale rest0
          txt = unlines ls
          want = length [a | a <- [-40000 .. 40000], S.run (S.parse (BS.pack txt)) a == 2026]
       in (txt, want) : go rest
    lines' :: Int -> Int -> [Word64] -> ([String], [Word64])
    lines' 0 _ rs = ([], rs)
    lines' n scale (a : b : c : d : e : rs) =
      let v w = fromIntegral (w `mod` fromIntegral (2 * scale + 1)) - scale :: Int
          base = if even a then "acc = acc + " ++ show (v b) else show (v b) ++ " - acc"
          base' = if even a then base else "acc = " ++ base
          cnd = if c `mod` 3 /= 0 then " if acc " ++ (if even d then "<" else ">") ++ " " ++ show (v e) else ""
          (rest, rs') = lines' (n - 1) scale rs
       in ((base' ++ cnd) : rest, rs')
    lines' _ _ rs = ([], rs)

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
