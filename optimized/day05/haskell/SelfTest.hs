-- | Puzzle examples, runnable from the binary via --self-test.
module SelfTest (run) where

import Control.Monad (unless)
import System.Exit (exitFailure)

import qualified Data.ByteString.Char8 as BS
import qualified Data.IntSet as IS
import qualified Solution as S

cases :: [(String, String, String)] -- (name, expected, actual)
cases =
  [ ("part 1 count", "22", show (IS.size (S.reachable ex 3)))
  , ("part 1 example", "4268", S.part1 ex)
  , ("part 2 example", "35332647", S.part2 ex)
  ]
    ++ [ (b ++ " on " ++ show v, show w, show (S.press (button b) v))
       | (b, v, w) <- [ ("[3]", 0, 3), ("[3]", 3, 33), ("[*11]", 123, 1353), ("[/7]", 118, 16), ("[1->8]", 101, 808)
                      , ("[0->8]", 0, 8), ("[oct]", 123, 173), ("[bksp]", 26, 2), ("[1->0]", 10, 0), ("[12->3]", 1212, 33 :: Int) ] ]
  where
    ex = S.parse (BS.pack "[9] [*9] [/2] [1->9] [oct] [bksp]\n")
    button s = head' (S.buttons (S.parse (BS.pack s)))
    head' (x : _) = x
    head' [] = error "no button"

run :: IO ()
run = do
  let failed = [name ++ ": expected " ++ e ++ ", got " ++ a | (name, e, a) <- cases, e /= a]
  mapM_ putStrLn failed
  unless (null failed) exitFailure
  putStrLn "self-test: OK"
