-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Data.ByteString.Char8 as BS ()

import qualified Solution as S

cases :: [(String, String, String)]
cases = [] -- (name, expected, actual), e.g. ("part 1 example", "42", S.part1 (S.parse (BS.pack example)))

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
