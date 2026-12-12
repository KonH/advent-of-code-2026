-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import qualified Data.Map.Strict as M
import Data.Array ((!))
import System.Exit (exitFailure)

import qualified Solution as S

cases :: [(String, String, String)]
cases =
  [ ("T mundane left -> right", "Just 6", show (S.mundaneDistances (rooms M.! 'T') ! (S.Left, S.Right)))
  , ("no expansion (25x25)", "40", show (S.solve rooms 0))
    -- 125x125, 625x625, 3125x3125: values checked by a plain BFS in the Go tests
  , ("1 expansion", "222", show (S.solve rooms 1))
  , ("2 expansions", "1168", show (S.solve rooms 2))
  , ("3 expansions", "6006", show (S.solve rooms 3))
  , ("part 1 example", "19472200", S.part1 rooms)
  ]
  where
    rooms = S.parse example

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
