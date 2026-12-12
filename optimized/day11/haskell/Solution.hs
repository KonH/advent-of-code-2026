{-# LANGUAGE BangPatterns #-}
-- | Day 11 (optimized set): Sprawling Warehouse.
--
-- Part 2 walks the program backwards from the output value 2026, keeping the set of values as two parallel
-- unboxed arrays (lower and upper ends) of closed intervals that are always sorted, disjoint and non-adjacent.
-- With that invariant every backward step is linear:
--
--   * unconditional add:     every end is shifted by -X (in place);
--   * unconditional reflect: every interval becomes [X - hi, X - lo] and the order is reversed (in place);
--   * conditional:           the preimages from the "taken" region and the originals from the "skipped" region are
--                            two individually ordered streams on opposite sides of Y. Binary search finds the
--                            needed range, the streams are written one after the other into the second buffer,
--                            and only the single junction between them can be adjacent and is merged there.
--
-- Consecutive unconditional instructions are fused into one backward map during parsing. If the text does not
-- follow the expected grammar, the baseline's general sort-and-merge algorithm is used instead.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input, Instr (..), Interval, parse, run, preimages, part1, part2) where

import Control.DeepSeq (NFData (..))
import Control.Monad.ST (ST, runST)
import Data.Array.Base (unsafeRead, unsafeWrite)
import Data.Array.ST (STUArray, newArray_)
import qualified Data.ByteString.Char8 as BS
import Data.List (foldl', sort)

item :: Int
item = 2026

-- | One line: reflect = acc = X - acc (otherwise acc = acc + X); cond 0 = always, 1 = if acc < Y, 2 = if acc > Y.
data Instr = Instr { iReflect :: !Bool, iX :: !Int, iCond :: !Int, iY :: !Int }

-- | Backward step. kind 0: v -> v + a; kind 1: v -> a - v; kind 2: conditional (a = X, y = Y, refl, cond).
data Step = Step { sKind :: !Int, sA :: !Int, sY :: !Int, sRefl :: !Bool, sCond :: !Int }

data Input = Input { program :: [Instr], backward :: Maybe [Step] }

instance NFData Instr where rnf i = i `seq` ()
instance NFData Step where rnf s = s `seq` ()
instance NFData Input where rnf (Input p b) = rnf p `seq` rnf b

type Interval = (Int, Int)

-- ---------------------------------------------------------------------------------------------------------
-- Parsing

parse :: BS.ByteString -> Input
parse text = case mapM fastLine toks of
  Just prog -> Input prog (Just (buildBackward prog))
  Nothing -> Input (map generalLine toks) Nothing
  where
    toks = filter (not . null) (map BS.words (BS.lines text))

int :: BS.ByteString -> Maybe Int
int t = case BS.readInt t of
  Just (v, r) | BS.null r -> Just v
  _ -> Nothing

-- Grammar: acc = acc + X | acc = X - acc, optionally followed by: if acc < Y | if acc > Y
fastLine :: [BS.ByteString] -> Maybe Instr
fastLine ts = case ts of
  [a, e, b, p, x] | isAcc a && isEq e && isAcc b && p == plus -> (\v -> Instr False v 0 0) <$> int x
  [a, e, x, m, b] | isAcc a && isEq e && m == minus && isAcc b -> (\v -> Instr True v 0 0) <$> int x
  [a, e, b, p, x, i, c, o, y] | isAcc a && isEq e && isAcc b && p == plus && isIf i && isAcc c -> cond False o x y
  [a, e, x, m, b, i, c, o, y] | isAcc a && isEq e && m == minus && isAcc b && isIf i && isAcc c -> cond True o x y
  _ -> Nothing
  where
    isAcc = (== BS.pack "acc")
    isEq = (== BS.pack "=")
    isIf = (== BS.pack "if")
    plus = BS.pack "+"
    minus = BS.pack "-"
    cond r o x y = do
      xv <- int x
      yv <- int y
      c <- if o == BS.pack "<" then Just 1 else if o == BS.pack ">" then Just 2 else Nothing
      pure (Instr r xv c yv)

-- Lenient parser used when the strict grammar check fails (index based, like the baseline).
generalLine :: [BS.ByteString] -> Instr
generalLine t =
  let refl = (t !! 2) /= BS.pack "acc"
      x = rd (if refl then t !! 2 else t !! 4)
      (c, y)
        | length t > 5 = (if t !! (length t - 2) == BS.pack "<" then 1 else 2, rd (last t))
        | otherwise = (0, 0)
   in Instr refl x c y
  where
    rd s = maybe 0 fst (BS.readInt s)

-- Composes the backward maps of consecutive unconditional instructions (last instruction first).
buildBackward :: [Instr] -> [Step]
buildBackward = go . reverse
  where
    go [] = []
    go (i : rest)
      | iCond i /= 0 = Step 2 (iX i) (iY i) (iReflect i) (iCond i) : go rest
      | otherwise = fuse (iReflect i) (negate (iX i)) (iX i) rest
    -- current composed map: v -> v + a (not refl) or v -> c - v (refl)
    fuse !refl !a !c (n : rest)
      | iCond n == 0 =
          if not (iReflect n)
            then (if not refl then fuse refl (a - iX n) c rest else fuse refl a (c - iX n) rest)
            else (if not refl then fuse True a (iX n - a) rest else fuse False (iX n - c) c rest)
    fuse refl a c rest = (if refl then Step 1 c 0 False 0 else Step 0 a 0 False 0) : go rest

-- ---------------------------------------------------------------------------------------------------------
-- Part 1

run :: Input -> Int -> Int
run inp start = foldl' step start (program inp)
  where
    step !acc (Instr r x c y)
      | c == 1 && not (acc < y) = acc
      | c == 2 && not (acc > y) = acc
      | r = x - acc
      | otherwise = acc + x

part1 :: Input -> String
part1 inp = show (run inp item)

-- ---------------------------------------------------------------------------------------------------------
-- Part 2: backward interval propagation

data Buf s = Buf !(STUArray s Int Int) !(STUArray s Int Int) !Int

newBuf :: Int -> ST s (Buf s)
newBuf cap = do
  lo <- newArray_ (0, cap)
  hi <- newArray_ (0, cap)
  pure (Buf lo hi cap)

-- Returns the final buffer and the number of intervals in it.
propagate :: [Step] -> Int -> ST s (Buf s, Int)
propagate steps target = do
  a0@(Buf lo0 hi0 _) <- newBuf 1024
  b0 <- newBuf 1024
  unsafeWrite lo0 0 target
  unsafeWrite hi0 0 target
  go steps a0 b0 1
  where
    go [] a _ !k = pure (a, k)
    go (st : rest) a@(Buf slo shi _) b !k = case sKind st of
      0 -> do
        let c = sA st
            loop !i | i >= k = pure ()
                    | otherwise = do
                        l <- unsafeRead slo i
                        h <- unsafeRead shi i
                        unsafeWrite slo i (l + c)
                        unsafeWrite shi i (h + c)
                        loop (i + 1)
        if c /= 0 then loop 0 else pure ()
        go rest a b k
      1 -> do
        let c = sA st
            -- in place: new[i] = (c - hi[k-1-i], c - lo[k-1-i]); swap pairs from both ends
            loop !i !j
              | i > j = pure ()
              | i == j = do
                  l <- unsafeRead slo i
                  h <- unsafeRead shi i
                  unsafeWrite slo i (c - h)
                  unsafeWrite shi i (c - l)
              | otherwise = do
                  li <- unsafeRead slo i
                  hi' <- unsafeRead shi i
                  lj <- unsafeRead slo j
                  hj <- unsafeRead shi j
                  unsafeWrite slo i (c - hj)
                  unsafeWrite shi i (c - lj)
                  unsafeWrite slo j (c - hi')
                  unsafeWrite shi j (c - li)
                  loop (i + 1) (j - 1)
        loop 0 (k - 1)
        go rest a b k
      _ -> do
        b'@(Buf dlo dhi _) <- ensure b (2 * k + 4)
        (n0, left) <- condStep slo shi k dlo dhi st
        -- merge the single possible junction between the two streams
        n <-
          if left > 0 && left < n0
            then do
              l1 <- unsafeRead dlo left
              h0 <- unsafeRead dhi (left - 1)
              if l1 <= h0 + 1
                then do
                  h1 <- unsafeRead dhi left
                  unsafeWrite dhi (left - 1) (max h0 h1)
                  let shiftDown !q | q >= n0 = pure ()
                                   | otherwise = do
                                       unsafeRead dlo q >>= unsafeWrite dlo (q - 1)
                                       unsafeRead dhi q >>= unsafeWrite dhi (q - 1)
                                       shiftDown (q + 1)
                  shiftDown (left + 1)
                  pure (n0 - 1)
                else pure n0
            else pure n0
        go rest b' a n
    ensure buf@(Buf _ _ cap) need
      | cap >= need = pure buf
      | otherwise = newBuf (3 * need)

-- First index in [0,k) with hi >= v (k if none).
firstHiGe :: STUArray s Int Int -> Int -> Int -> ST s Int
firstHiGe shi k v = bs 0 k
  where
    bs !l !h | l >= h = pure l
             | otherwise = do
                 let m = (l + h) `div` 2
                 x <- unsafeRead shi m
                 if x < v then bs (m + 1) h else bs l m

-- Number of intervals with lo <= v.
firstLoGt :: STUArray s Int Int -> Int -> Int -> ST s Int
firstLoGt slo k v = bs 0 k
  where
    bs !l !h | l >= h = pure l
             | otherwise = do
                 let m = (l + h) `div` 2
                 x <- unsafeRead slo m
                 if x <= v then bs (m + 1) h else bs l m

-- Writes the backward image of s[0,k) under a conditional instruction into d; returns (count, left stream length).
condStep :: STUArray s Int Int -> STUArray s Int Int -> Int -> STUArray s Int Int -> STUArray s Int Int -> Step -> ST s (Int, Int)
condStep slo shi k dlo dhi st
  | sCond st == 1 = do
      -- left = taken region (-inf, y-1]: preimages; right = skipped region [y, +inf): originals
      let thi = y - 1
      n1 <-
        if not refl
          then do
            j <- firstLoGt slo k (thi + x)
            copyShift 0 j 0
            clampHi j thi
            pure j
          else do
            a <- firstHiGe shi k (x - thi)
            let n = k - a
            copyRefl (k - 1) a 0
            clampHi n thi
            pure n
      i <- firstHiGe shi k y
      copyPlain i k n1
      if i < k
        then do
          l <- unsafeRead dlo n1
          if l < y then unsafeWrite dlo n1 y else pure ()
        else pure ()
      pure (n1 + (k - i), n1)
  | otherwise = do
      -- left = skipped region (-inf, y]: originals; right = taken region [y+1, +inf): preimages
      j <- firstLoGt slo k y
      copyPlain 0 j 0
      clampHi j y
      let tlo = y + 1
      n2 <-
        if not refl
          then do
            i <- firstHiGe shi k (tlo + x)
            copyShift i k j
            pure (j + (k - i))
          else do
            b <- firstLoGt slo k (x - tlo)
            copyRefl (b - 1) 0 j
            pure (j + b)
      if n2 > j
        then do
          l <- unsafeRead dlo j
          if l < tlo then unsafeWrite dlo j tlo else pure ()
        else pure ()
      pure (n2, j)
  where
    x = sA st
    y = sY st
    refl = sRefl st
    -- d[o + (q - from)] = s[q] - x for q in [from, to)
    copyShift !from !to !o = go from o
      where go !q !w | q >= to = pure ()
                     | otherwise = do
                         l <- unsafeRead slo q
                         h <- unsafeRead shi q
                         unsafeWrite dlo w (l - x)
                         unsafeWrite dhi w (h - x)
                         go (q + 1) (w + 1)
    -- d[w++] = (x - hi[q], x - lo[q]) for q from hiQ down to loQ
    copyRefl !hiQ !loQ !o = go hiQ o
      where go !q !w | q < loQ = pure ()
                     | otherwise = do
                         l <- unsafeRead slo q
                         h <- unsafeRead shi q
                         unsafeWrite dlo w (x - h)
                         unsafeWrite dhi w (x - l)
                         go (q - 1) (w + 1)
    copyPlain !from !to !o = go from o
      where go !q !w | q >= to = pure ()
                     | otherwise = do
                         unsafeRead slo q >>= unsafeWrite dlo w
                         unsafeRead shi q >>= unsafeWrite dhi w
                         go (q + 1) (w + 1)
    -- clamp the upper end of the last written interval of the left stream
    clampHi n lim
      | n > 0 = do
          h <- unsafeRead dhi (n - 1)
          if h > lim then unsafeWrite dhi (n - 1) lim else pure ()
      | otherwise = pure ()

-- The baseline's general algorithm (sort and merge after every step) as the fallback and as a test reference.
generic :: [Instr] -> Int -> [Interval]
generic prog target = foldl' step [(target, target)] (reverse prog)
  where
    negInf = minBound `div` 4
    posInf = maxBound `div` 4
    step set (Instr r x c y) = merge (sort (concatMap back set))
      where
        inv (lo, hi) = if r then (x - hi, x - lo) else (lo - x, hi - x)
        back iv
          | c == 0 = [inv iv]
          | otherwise = inter (inv iv) taken ++ inter iv skipped
        (taken, skipped)
          | c == 1 = ((negInf, y - 1), (y, posInf))
          | otherwise = ((y + 1, posInf), (negInf, y))
        inter (aLo, aHi) (bLo, bHi) = [(max aLo bLo, min aHi bHi) | max aLo bLo <= min aHi bHi]
    merge ((aLo, aHi) : (bLo, bHi) : rest)
      | bLo <= aHi + 1 = merge ((aLo, max aHi bHi) : rest)
      | otherwise = (aLo, aHi) : merge ((bLo, bHi) : rest)
    merge xs = xs

-- | All inputs whose program output is the target, as sorted disjoint intervals.
preimages :: Input -> Int -> [Interval]
preimages inp target = case backward inp of
  Nothing -> generic (program inp) target
  Just steps -> runST $ do
    (Buf lo hi _, k) <- propagate steps target
    let collect !i acc | i < 0 = pure acc
                       | otherwise = do
                           l <- unsafeRead lo i
                           h <- unsafeRead hi i
                           collect (i - 1) ((l, h) : acc)
    collect (k - 1) []

part2 :: Input -> String
part2 inp = show $ case backward inp of
  Nothing -> sum [hi - lo + 1 | (lo, hi) <- generic (program inp) item]
  Just steps -> runST $ do
    (Buf lo hi _, k) <- propagate steps item
    let total !i !acc | i >= k = pure acc
                      | otherwise = do
                          l <- unsafeRead lo i
                          h <- unsafeRead hi i
                          total (i + 1) (acc + h - l + 1)
    total 0 0
