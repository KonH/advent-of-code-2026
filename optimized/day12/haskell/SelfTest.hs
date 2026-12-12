-- | Puzzle examples, runnable from the binary via --self-test, plus random workshops compared against the baseline
-- algorithm ('S.solveReference').
module SelfTest (run) where

import Control.Monad (unless)
import Data.Bits (shiftL, shiftR, xor, (.&.))
import qualified Data.ByteString.Char8 as BS
import Data.Word (Word64)
import System.Exit (exitFailure)

import qualified Solution as S

cases :: [(String, String, String)]
cases =
  [ ("no expansion (25x25)", "40", show (S.solve rooms 0))
    -- 125x125, 625x625, 3125x3125: values checked by a plain BFS in the baseline Go tests
  , ("1 expansion", "222", show (S.solve rooms 1))
  , ("2 expansions", "1168", show (S.solve rooms 2))
  , ("3 expansions", "6006", show (S.solve rooms 3))
  , ("part 1 example", "19472200", S.part1 rooms)
  , ("reference part 1 example", "19472200", show (S.solveReference rooms S.expansions))
  ]
    ++ randomCases
  where
    rooms = S.parse (BS.pack example)

-- | xorshift64 stream
randoms :: Word64 -> [Word64]
randoms = drop 1 . iterate (\x0 -> let x1 = x0 `xor` (x0 `shiftL` 13); x2 = x1 `xor` (x1 `shiftR` 7) in x2 `xor` (x2 `shiftL` 17))

-- | Random workshops: doorways open, interior floor with probability p.
randomCases :: [(String, String, String)]
randomCases = concat (zipWith one [0 .. 149] (chunk (randoms 12)))
  where
    chunk xs = let (a, b) = splitAt 600 xs in a : chunk b
    one :: Int -> [Word64] -> [(String, String, String)]
    one trial rs =
      let rc = 1 + trial `mod` 5
          n = 3 + 2 * (trial `mod` 3)
          m = n `div` 2
          p = 0.45 + 0.08 * fromIntegral (trial `mod` 7) :: Double
          alphabet = "TabcdefgXYZ"
          (nameRs, wallRs) = splitAt (rc * n * n) rs
          nameAt r i j = alphabet !! fromIntegral ((nameRs !! (r * n * n + i * n + j)) `mod` fromIntegral rc)
          floorAt r i j = fromIntegral ((wallRs !! (r * n * n + i * n + j)) .&. 1023) / 1024 < p
          cell r i j
            | (i == 0 || i == n - 1) && j == m = '.'
            | (j == 0 || j == n - 1) && i == m = '.'
            | i == 0 || i == n - 1 || j == 0 || j == n - 1 = '#'
            | floorAt r i j = '.'
            | otherwise = '#'
          room r =
            ["Room \"" ++ [alphabet !! r] ++ "\":", ""]
              ++ [[nameAt r i j | j <- [0 .. n - 1]] | i <- [0 .. n - 1]]
              ++ [""]
              ++ [[cell r i j | j <- [0 .. n - 1]] | i <- [0 .. n - 1]]
              ++ ["", ""]
          inp = S.parse (BS.pack (unlines (concatMap room [0 .. rc - 1])))
          maxLevel = if n <= 5 then 6 else 3
       in [ ("random trial " ++ show trial ++ " level " ++ show k, show (S.solveReference inp k), show (S.solve inp k))
          | k <- [0 .. maxLevel]
          ]

example :: String
example =
  unlines
    [ "Room \"T\":"
    , ""
    , "92tt9"
    , "2929t"
    , "TTt2T"
    , "ttt29"
    , "99t9t"
    , ""
    , "##.##"
    , "##..#"
    , "..#.."
    , "#...#"
    , "##.##"
    , ""
    , ""
    , "Room \"t\":"
    , ""
    , "t9tt9"
    , "9t2tt"
    , "t9t9t"
    , "tt22t"
    , "9tt29"
    , ""
    , "##.##"
    , "##..#"
    , "..#.."
    , "#..##"
    , "##.##"
    , ""
    , ""
    , "Room \"9\":"
    , ""
    , "92229"
    , "ttt9t"
    , "t2ttt"
    , "t9t29"
    , "9tt9t"
    , ""
    , "##.##"
    , "###.#"
    , "..#.."
    , "#.###"
    , "##.##"
    , ""
    , ""
    , "Room \"2\":"
    , ""
    , "92299"
    , "222t2"
    , "222t2"
    , "9t222"
    , "29229"
    , ""
    , "##.##"
    , "#..##"
    , "..#.."
    , "##..#"
    , "##.##"
    ]

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
