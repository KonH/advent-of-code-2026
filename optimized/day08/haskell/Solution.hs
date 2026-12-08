{-# LANGUAGE BangPatterns, DeriveGeneric, DeriveAnyClass, OverloadedStrings #-}
-- | Day 8 solution (optimized set). The baseline follows the copies back letter by letter (16 letters x 3-6 hops,
-- each with a square root) over a boxed Char array. A run of consecutive positions inside one step's block is a
-- copy of a run of consecutive source positions read backwards, so the whole password range is mapped at once:
-- split it at block boundaries, map each piece to its reversed source range and recurse, writing the letters
-- straight into one output buffer (forwards or backwards). The recursion ends inside a short prefix of the extended string (the seed
-- grown by whole steps to <= 64 letters), so the many short blocks near the start never need a hop of their own.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input (..), parse, part1, part2, password, extend) where

import Control.DeepSeq (NFData)
import qualified Data.ByteString.Char8 as BS
import qualified Data.ByteString.Internal as BSI
import qualified Data.ByteString.Unsafe as BSU
import Data.Word (Word8)
import Foreign.Ptr (Ptr)
import Foreign.Storable (peekByteOff, pokeByteOff)
import GHC.Generics (Generic)

-- | The seed letters (a slice of the input) and the 1-based position / length of the password.
data Input = Input
  { seed :: !BS.ByteString
  , start :: !Int
  , len :: !Int
  }
  deriving (Show, Eq, Generic, NFData)

-- | Lines @Seed: abcde@, @Password start: 60@, @Password length: 8@ (any order).
parse :: BS.ByteString -> Input
parse text = check (foldl field (Input BS.empty 0 (-1)) (BS.lines text))
  where
    field inp line = case BS.break (== ':') line of
      (_, rest) | BS.null rest -> inp
      (key, rest) ->
        let v = BS.dropWhileEnd isBlank (BS.dropWhile isBlank (BS.tail rest))
         in case key of
              "Seed" -> inp {seed = v}
              "Password start" -> inp {start = number v}
              "Password length" -> inp {len = number v}
              _ -> error ("unknown field " ++ BS.unpack key)
    isBlank c = c == ' ' || c == '\r'
    number v = case BS.readInt v of
      Just (n, r) | BS.null r -> n
      _ -> error "bad number"
    check inp
      | BS.length (seed inp) < 2 || start inp < 1 || len inp < 0 = error "bad input"
      | otherwise = inp

-- | Smallest k with k(k+1)/2 >= a (floating-point estimate, corrected exactly).
step :: Int -> Int
step a = down (up (floor (sqrt (2 * fromIntegral a :: Double))))
  where
    up !k = if k * (k + 1) `quot` 2 < a then up (k + 1) else k
    down !k = if k > 1 && (k - 1) * k `quot` 2 >= a then down (k - 1) else k

-- | The @count@ letters starting at 1-based @from@ of the extended string, written straight into one buffer.
password :: BS.ByteString -> Int -> Int -> String
password sd from count = BS.unpack (BSI.unsafeCreate count (\out -> fill out from count 0 1))
  where
    seedLen = BS.length sd
    -- the seed grown by whole steps while it stays <= 64 letters (one small buffer)
    size = grownSize seedLen 1
    grownSize !s !k = if s + k <= 64 then grownSize (s + k) (k + 1) else s
    grown
      | seedLen > 256 = sd
      | otherwise = BSI.unsafeCreate size $ \g -> do
          mapM_ (\i -> pokeByteOff g i (BSU.unsafeIndex sd i)) [0 .. seedLen - 1]
          let go !s !k
                | s + k <= 64 = do
                    mapM_ (\j -> (peekByteOff g (2 * k - 2 - j) :: IO Word8) >>= pokeByteOff g (s + j)) [0 .. k - 1]
                    go (s + k) (k + 1)
                | otherwise = pure ()
          go seedLen 1
    gsize = BS.length grown
    -- letters p .. p+n-1 go to out[at], out[at+dir], ...
    fill :: Ptr Word8 -> Int -> Int -> Int -> Int -> IO ()
    fill out = go
      where
        go !p !n !at !dir
          | n <= 0 = pure ()
          | p <= gsize = do
              let m = min n (gsize - p + 1)
              mapM_ (\i -> pokeByteOff out (at + i * dir) (BSU.unsafeIndex grown (p - 1 + i))) [0 .. m - 1]
              go (p + m) (n - m) (at + m * dir) dir
          | otherwise = do
              let a = p - seedLen -- a-th appended letter
                  k = step a
                  m = min n (k * (k + 1) `quot` 2 - a + 1) -- letters left in step k's block
                  src = 2 * k - 1 - (a - (k - 1) * k `quot` 2 - 1) -- source of the first one; the rest descend
              go (src - m + 1) m (at + (m - 1) * dir) (negate dir)
              go (p + m) (n - m) (at + m * dir) dir

-- | The extended string after the given number of steps (brute force, for the self-test).
extend :: String -> Int -> String
extend s0 steps = foldl grow s0 [1 .. steps]
  where
    grow s n = s ++ reverse (take n (drop (n - 1) s))

part1 :: Input -> String
part1 inp = password (seed inp) (start inp) (len inp)

-- | Part 2 moves the password start forward by 10^14 letters.
part2Offset :: Int
part2Offset = 100000000000000

part2 :: Input -> String
part2 inp = password (seed inp) (start inp + part2Offset) (len inp)
