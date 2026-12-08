{-# LANGUAGE BangPatterns #-}
-- | Day 4 (optimized set). A program of length p fits iff no two readable positions whose distance is a multiple
-- of p have different colours.
-- Part 1: a barcode of <= 8 symbols is one Word64 (a byte per symbol, '?' = 0, colours 1..6); comparing it with
-- itself shifted by d bytes (SWAR "both readable and different") gives a 7-bit mask of conflicting distances, and a
-- constant table gives the smallest period none of whose multiples conflicts - no per-symbol loops.
-- Part 2: periods are rejected by the first direct conflict between positions i and i + p (almost every wrong
-- period dies within a few positions); a survivor gets the exact check f[i] = c[i] if readable else f[i - p]
-- (the last readable colour of its class) in an unboxed ST array.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input, parse, part1, part2) where

import Control.DeepSeq (NFData (..), rwhnf)
import Control.Monad.ST (ST, runST)
import Data.Array.Base (unsafeAt, unsafeRead, unsafeWrite)
import Data.Array.ST (STUArray, newArray)
import Data.Array.Unboxed (UArray, bounds, listArray)
import Data.Bits (testBit, unsafeShiftL, unsafeShiftR, xor, (.&.), (.|.))
import qualified Data.ByteString as B
import qualified Data.ByteString.Unsafe as BU
import Data.Word (Word64, Word8)

-- | Codes of all barcodes glued without line breaks (= part 2's barcode) and the line start offsets.
data Input = Input !B.ByteString !(UArray Int Int)

instance NFData Input where
  rnf = rwhnf

codeOf :: UArray Word8 Word8 -- 0 '?', 1..6 colours, 254 separators, 255 invalid
codeOf = listArray (0, 255) [code b | b <- [0 .. 255]]
  where
    code b
      | b == 63 = 0
      | b == 10 || b == 13 = 254
      | otherwise = maybe 255 (fromIntegral . (+ 1)) (lookup b (zip (map (fromIntegral . fromEnum) "roygbv") [0 :: Int ..]))

-- | One table-driven 'B.map' (a tight C-like loop), one 'B.filter' to drop the separators; the line starts come
-- from the separator positions (a line starting after k separators starts k bytes earlier in the glued codes).
parse :: B.ByteString -> Input
parse s
  | B.elem 255 mapped = error "bad symbol"
  | otherwise = Input codes (listArray (0, length starts - 1) starts)
  where
    mapped = B.map (unsafeAt codeOf . fromIntegral) s
    codes = B.filter (< 254) mapped
    seps = B.elemIndices 254 mapped ++ [B.length mapped]
    starts = go 0 0 seps
    -- prev = position just after the previous separator, k = separators so far
    go !prev !k (e : es)
      | e > prev = (prev - k) : go (e + 1) (k + 1) es
      | otherwise = go (e + 1) (k + 1) es
    go _ _ [] = [B.length codes]

-- | answers ! (n * 128 + conflict bits for d = 1..7): smallest p < n none of whose multiples conflicts, else n.
answers :: UArray Int Int
answers = listArray (0, 9 * 128 - 1) [answer n c | n <- [0 .. 8], c <- [0 .. 127 :: Int]]
  where
    answer n c = case [p | p <- [1 .. n - 1], and [not (testBit c (d - 1)) | d <- [p, 2 * p .. n - 1]]] of
      (p : _) -> p
      [] -> max n 1

nonZero :: Word64 -> Word64
nonZero x = (x + 0x7F7F7F7F7F7F7F7F) .&. 0x8080808080808080 -- bytes are <= 7: no carries
{-# INLINE nonZero #-}

conflictBits :: Word64 -> Int
conflictBits x = go 1 0
  where
    nx = nonZero x
    go :: Int -> Int -> Int
    go !d !acc
      | d >= 8 = acc
      | otherwise =
          let y = x `unsafeShiftR` (8 * d)
              t = nx .&. (nx `unsafeShiftR` (8 * d)) .&. nonZero (x `xor` y)
           in go (d + 1) (if t /= 0 then acc .|. (1 `unsafeShiftL` (d - 1)) else acc)

wordAt :: B.ByteString -> Int -> Int -> Word64
wordAt c start n = go 0 0
  where
    go !k !w
      | k >= n = w
      | otherwise = go (k + 1) (w .|. (fromIntegral (BU.unsafeIndex c (start + k)) `unsafeShiftL` (8 * k)))

-- | Shortest program for the barcode c[off .. off + n).
minPeriod :: B.ByteString -> Int -> Int -> Int
minPeriod c off n = runST $ do
  f <- newArray (0, max 0 (n - 1)) 0 :: ST s (STUArray s Int Word8)
  let at i = BU.unsafeIndex c (off + i)
      pairConflict !p = go 0
        where
          go !i
            | i + p >= n = False
            | otherwise = let a = at i; b = at (i + p) in (a /= 0 && b /= 0 && a /= b) || go (i + 1)
      exact !p = do
        mapM_ (\i -> unsafeWrite f i (at i)) [0 .. min p n - 1]
        let go !i
              | i >= n = pure True
              | otherwise = do
                  prev <- unsafeRead f (i - p)
                  let cur = at i
                  if cur /= 0 && prev /= 0 && cur /= prev
                    then pure False
                    else unsafeWrite f i (if cur /= 0 then cur else prev) >> go (i + 1)
        go p
      search !p
        | p >= n = pure (max n 1)
        | pairConflict p = search (p + 1)
        | otherwise = do
            ok <- exact p
            if ok then pure p else search (p + 1)
  search 1

part1 :: Input -> String
part1 (Input c st) = show (go 0 0)
  where
    (_, hi) = bounds st
    go !l !acc
      | l >= hi = acc
      | otherwise =
          let start = unsafeAt st l
              n = unsafeAt st (l + 1) - start
              p = if n <= 8 then unsafeAt answers (n * 128 + conflictBits (wordAt c start n)) else minPeriod c start n
           in go (l + 1) (acc + p)

part2 :: Input -> String
part2 (Input c _) = show (minPeriod c 0 (B.length c))
