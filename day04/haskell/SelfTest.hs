-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Solution as S

cases :: [(String, String, String)] -- (name, expected, actual)
cases =
  [ ("min periods", show [3, 2, 5, 4, 1, 1 :: Int], show (map S.minPeriod (S.parse ex)))
  , ("part 1 example", "16", S.part1 (S.parse ex))
  , ("part 2 example", "16", S.part2 (S.parse ex2))
  ]
  where
    ex = "rgbrgbrgbr\n?rv\no??v???y\n??bg?v??\n??b?????\n???\n"
    ex2 = "rro??\n?g\n?g???\n??r?????\n??g?\n??\nyy?v?o\n???v\nb?g??\n?y??v?or\n????r?o\n??\n?????\n?r??v?r\n"

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
