{-# LANGUAGE BangPatterns #-}
-- | Day 3 (optimized set): fix one corner on a tree instead of sweeping every edge vector over every row.
-- With corner p = (x, y) and edge vector (dx, dy), dx >= 1, dy >= 0, the other corners are
-- q = (x+dx, y+dy) on row y+dy, c3 = (x+dx-dy, y+dx+dy) on diagonal col-row = x-y-2dy (independent of dx) and
-- c4 = (x-dy, y+dx) on column x-dy; so for a fixed tree and dy all dx are tested at once by ANDing the row,
-- column and diagonal bit windows that start just after the tree and counting the bits (popCount).
-- All bit sets live in one flat unboxed Word64 array built in ST.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input, parse, part1, part2) where

import Control.DeepSeq (NFData (..), rwhnf)
import Control.Monad (forM_, when)
import Data.Array.Base (unsafeAt, unsafeRead, unsafeWrite)
import Data.Array.ST (newArray, runSTUArray)
import Data.Array.Unboxed (UArray, bounds, listArray)
import Data.Bits (popCount, shiftL, shiftR, unsafeShiftL, unsafeShiftR, (.&.), (.|.))
import qualified Data.ByteString.Char8 as BS
import qualified Data.ByteString.Unsafe as BU
import Data.Word (Word64)

-- | Words per bit set: 255 cells + room for a 64-bit window that starts near the end.
stride :: Int
stride = 9

data Input = Input
  { width, height :: !Int
  , sets :: !(UArray Int Word64) -- rows (r), then columns (height + c), then diagonals (height + width + c - r + height - 1)
  , trees :: !(UArray Int Int) -- (r << 8) | c
  }

instance NFData Input where
  rnf = rwhnf

parse :: BS.ByteString -> Input
parse s = Input w h bitsets (listArray (0, length ts - 1) ts)
  where
    ls = filter (not . BS.null) . map (\l -> if BS.null l || BS.last l /= '\r' then l else BS.init l) $ BS.lines s
    h = length ls
    w = maximum (0 : map BS.length ls)
    ts = [r `shiftL` 8 .|. c | (r, l) <- zip [0 ..] ls, c <- BS.elemIndices '#' l]
    nsets = h + w + w + h
    bitsets = runSTUArray $ do
      a <- newArray (0, nsets * stride - 1) 0
      let set k i = do
            let ix = k * stride + i `unsafeShiftR` 6
            old <- unsafeRead a ix
            unsafeWrite a ix (old .|. (1 `unsafeShiftL` (i .&. 63)))
      forM_ (zip [0 ..] ls) $ \(r, l) ->
        forM_ [0 .. BS.length l - 1] $ \c ->
          when (BU.unsafeIndex l c == 35) $ do
            set r c
            set (h + c) r
            set (h + w + c - r + h - 1) r
      pure a

-- | Bits [bit, bit + 64) of bit set k.
window :: UArray Int Word64 -> Int -> Int -> Word64
window a k bit
  | o == 0 = lo
  | otherwise = (lo `unsafeShiftR` o) .|. (unsafeAt a (i + 1) `unsafeShiftL` (64 - o))
  where
    i = k * stride + bit `unsafeShiftR` 6
    o = bit .&. 63
    lo = unsafeAt a i
{-# INLINE window #-}

lowBits :: Word64 -> Int -> Word64
lowBits m n = if n >= 64 then m else m .&. ((1 `shiftL` n) - 1)
{-# INLINE lowBits #-}

-- | Number of dx in [1, len] whose three remaining corners are trees.
countRun :: UArray Int Word64 -> Int -> Int -> Int -> Int -> Int -> Int -> Int -> Int
countRun a ka sa kb sb kc sc len = go 0 0
  where
    go !k !n
      | k >= len = n
      | otherwise =
          let m = window a ka (sa + k) .&. window a kb (sb + k) .&. window a kc (sc + k)
           in go (k + 64) (n + popCount (lowBits m (len - k)))
{-# INLINE countRun #-}

part1 :: Input -> String
part1 (Input w h a ts) = show (go 0 0)
  where
    nt = snd (bounds ts)
    go !i !acc
      | i > nt = acc
      | otherwise =
          let t = unsafeAt ts i; x = t .&. 255; y = t `shiftR` 8
              len = min (w - 1 - x) (h - 1 - y)
           in go (i + 1) (if len <= 0 then acc else acc + countRun a y (x + 1) (h + x) (y + 1) (h + w + x - y + h - 1) (y + 1) len)

part2 :: Input -> String
part2 (Input w h a ts) = show (go 0 0)
  where
    nt = snd (bounds ts)
    go !i !acc
      | i > nt = acc
      | otherwise =
          let t = unsafeAt ts i; x = t .&. 255; y = t `shiftR` 8
              dyMax = minimum [x, h - 2 - y, (x - y + h - 1) `div` 2]
              inner !dy !s
                | dy > dyMax = s
                | otherwise =
                    inner (dy + 1) (s + countRun a (y + dy) (x + 1) (h + x - dy) (y + 1) (h + w + x - y - 2 * dy + h - 1) (y + dy + 1)
                                                 (min (w - 1 - x) (h - 1 - y - dy)))
           in go (i + 1) (if x >= w - 1 then acc else inner 0 acc)

