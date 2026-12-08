-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Data.ByteString.Char8 as BS
import qualified Data.IntMap.Strict as IM

import qualified Solution as S

cases :: [(String, String, String)] -- (name, expected, actual)
cases =
  [ ("example B", "Just (10623,13546)", show (pos "B"))
  , ("example D", "Just (10501,13717)", show (pos "D"))
  , ("example G", "Nothing", show (pos "G"))
  , ("part 1 example", "10185,13797", S.part1 ex)
  , ("part 2 backwards", "3,8", S.part2 back)
  , ("forward cannot place X", "Nothing", show (S.nameId back "X" >>= (`IM.lookup` S.resolve back)))
  , ("Z unknown", "Nothing", show (S.nameId back "Z" >>= S.solve back))
  , ("long names", "2,3", S.part2 (S.parse (BS.pack "ABCDEFGHIJKLM is at 1,2\nABCDEFGHI is +2,+2 from ABCDEFGHIJKLM\nX is between ABCDEFGHI and ABCDEFGHIJKLM\n")))
  ]
    ++ [("solver agrees " ++ nm, show (pos nm), show (S.nameId ex nm >>= S.solve ex)) | nm <- ["A", "B", "C", "D", "E", "F", "G", "H", "SHOVEL"]]
  where
    ex = S.parse (BS.pack "A is at 10606,13707\nB is +17,-161 from A\nC is -91,+60 from D\nE is at 10379,13888\nG is +0,-0 from H\nSHOVEL is between F and C\nF is at 9960,13817\nD is between E and B\n")
    back = S.parse (BS.pack "M is between P and Q\nP is +2,+0 from Q\nM is at 5,5\nX is -1,+3 from Q\nZ is between X and UNKNOWN\n")
    pos nm = S.nameId ex nm >>= (`IM.lookup` S.resolve ex)

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
