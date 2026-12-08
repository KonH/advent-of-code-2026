{-# LANGUAGE BangPatterns #-}
-- | Day 1 (optimized set): one pass over the raw bytes fills a dense unboxed histogram (@counts[id]@) in 'ST';
-- each part is one strict loop over the histogram that keeps the top three in registers.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input, parse, part1, part2) where

import Control.DeepSeq (NFData (..), rwhnf)
import Control.Monad.ST (ST)
import Data.Array.Base (unsafeAt, unsafeRead, unsafeWrite)
import Data.Array.ST (STUArray, newArray, runSTUArray, getBounds)
import Data.Array.Unboxed (UArray, bounds)
import qualified Data.ByteString as B
import qualified Data.ByteString.Unsafe as BU
import Data.Word (Word32, Word8)

-- | Dense histogram: counts ! id = occurrences of id (unboxed, so WHNF is already fully evaluated).
newtype Input = Input (UArray Int Word32)

instance NFData Input where
  rnf = rwhnf

parse :: B.ByteString -> Input
parse s = Input $ runSTUArray $ do
  arr0 <- newArray (0, 1023) 0
  scan arr0 0
  where
    !n = B.length s
    byte :: Int -> Word8
    byte = BU.unsafeIndex s
    -- fast path for "ddd\n" records; any other layout drops to the general number scanner at the same position
    scan :: STUArray st Int Word32 -> Int -> ST st (STUArray st Int Word32)
    scan !arr !i
      | i + 4 <= n
      , let a = byte i - 48; b = byte (i + 1) - 48; c = byte (i + 2) - 48
      , a <= 9, b <= 9, c <= 9, byte (i + 3) == 10 = do
          bump arr (fromIntegral a * 100 + fromIntegral b * 10 + fromIntegral c)
          scan arr (i + 4)
      | i >= n = pure arr
      | otherwise = generic arr i
    generic :: STUArray st Int Word32 -> Int -> ST st (STUArray st Int Word32)
    generic !arr !i
      | i >= n = pure arr
      | byte i - 48 > 9 = generic arr (i + 1) -- separator (space, newline, CR, tab)
      | otherwise = number arr i 0
    number !arr !i !v
      | i < n, let d = byte i - 48, d <= 9 = number arr (i + 1) (v * 10 + fromIntegral d)
      | otherwise = do
          (_, hi) <- getBounds arr
          arr' <- if v <= hi then pure arr else grow arr hi v
          bump arr' v
          generic arr' i
    bump arr k = unsafeRead arr k >>= unsafeWrite arr k . (+ 1)
    grow arr hi v = do
      let hi' = max v (2 * hi + 1)
      new <- newArray (0, hi') 0
      let copy !k | k > hi = pure new
                  | otherwise = unsafeRead arr k >>= unsafeWrite new k >> copy (k + 1)
      copy 0

-- | Scanning IDs in increasing order, a later ID enters the top three only with a strictly better count than the
-- current third (ties keep the smaller ID). Least common: 0 < x < t  <=>  x - 1 < t - 1 with Word32 wrap-around.
top3 :: Bool -> UArray Int Word32 -> Int
top3 mostCommon counts = go 0 c0 c0 c0 0 0 0
  where
    (_, hi) = bounds counts
    c0 = if mostCommon then 0 else maxBound
    better :: Word32 -> Word32 -> Bool
    better x t = if mostCommon then x > t else x - 1 < t - 1
    go !i !a !b !c !ia !ib !ic
      | i > hi = ia * ib * ic
      | not (better x c) = go (i + 1) a b c ia ib ic
      | better x a = go (i + 1) x a b i ia ib
      | better x b = go (i + 1) a x b ia i ib
      | otherwise = go (i + 1) a b x ia ib i
      where x = unsafeAt counts i

part1 :: Input -> String
part1 (Input c) = show (top3 True c)

part2 :: Input -> String
part2 (Input c) = show (top3 False c)
