-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Data.ByteString.Char8 as BS

import qualified Solution as S

cases :: [(String, String, String)] -- (name, expected, actual)
cases =
  [ ("example lights", "9", show (S.lights ex))
  , ("part 1 example", "6", S.part1 ex)
  , ("part 2 example", "(12,22)", show (S.place ex [(1, 11, 20), (2, 10, 22), (3, 12, 20)] 7))
  , ("part 2 spacing 2", "(24,44)", show (S.place ex [(1, 22, 40), (2, 20, 44), (3, 24, 40)] 7))
  , ("duplicate wires", "4", show (S.lights (S.parse (BS.pack "1-2\n2-1\n3-1,4\n4-2\n"))))
  , ("5x5 centre", "13", S.part1 grid5)
  , ("5x5 placement", "(3,3)", show (S.place grid5 [(1, 0, 0), (2, 0, 1), (6, 1, 0)] 19))
  , ("5x5 rotated", "(3,-3)", show (S.place grid5 [(1, 0, 0), (2, 1, 0), (6, 0, -1)] 19))
  ]
  where
    ex = S.parse (BS.pack "7-8\n6-9,8\n1-4,6\n5-7,6,2\n9-2,4\n3-1\n8-3\n")
    -- ids 1..25 row-major in a 5x5 grid, wires listed from the higher id, lines in a scrambled order
    grid5 = S.parse (BS.pack (concat [line i | i <- [13, 7, 25, 1, 19, 2, 24, 8, 12, 3, 18, 14, 9, 22, 4, 16, 20, 5, 10, 11, 15, 17, 21, 23, 6]]))
    line i =
      let (r, c) = ((i - 1) `div` 5, (i - 1) `mod` 5)
          lower = [i - 1 | c > 0] ++ [i - 5 | r > 0]
       in if null lower then "" else show i ++ "-" ++ commas (map show lower) ++ "\n"
    commas [] = ""
    commas [x] = x
    commas (x : xs) = x ++ "," ++ commas xs

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
