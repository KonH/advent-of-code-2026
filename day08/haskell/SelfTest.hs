-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Solution as S

example :: String
example = unlines ["Seed: abcde", "Password start: 60", "Password length: 8"]

cases :: [(String, String, String)] -- (name, expected, actual)
cases =
  [ ("parse", "(5,60,8)", show (S.seedLength ex, S.start ex, S.len ex))
  , ("step 4 string", "abcdeacbedccaed", S.extend "abcde" 4)
  , ("step 11 string", "abcdeacbedccaedebcaecdebcaaccdebcdeaccdebbedeaccdeacbedeaccdceacbedeacc", S.extend "abcde" 11)
  , ("part 1 example", "dceacbed", S.part1 ex)
  , ("part 2 example", "edebcaac", S.part2 ex)
  , ("lookup matches brute force", built, S.password other 1 (length built))
  ]
  where
    ex = S.parse example
    built = S.extend "xyzzyq" 200
    other = S.parse (unlines ["Seed: xyzzyq", "Password start: 1", "Password length: 1"])

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
