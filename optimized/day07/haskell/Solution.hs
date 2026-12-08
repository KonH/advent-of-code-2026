{-# LANGUAGE BangPatterns #-}
{-# LANGUAGE MagicHash #-}
{-# LANGUAGE UnboxedTuples #-}
{-# OPTIONS_GHC -Wno-x-partial #-}
-- | Day 7 (optimized set).
--  * parse: 'BS.words' per line, the word count gives the rule kind; a name (A-Z, at most 13 letters) is packed
--    base-27 into an Int key and given a dense id through an 'IntMap'.
--  * part 1: forward worklist ("any one rule is enough") with unboxed ST arrays and a CSR waiting list.
--  * part 2: weighted union-find with potentials (unboxed ST arrays) merges "at"/offset rules into components
--    (the origin is an extra node with value 0); every "between" rule becomes one equation over component values;
--    sparse elimination modulo the Mersenne prime 2^61-1 (128-bit products via 'timesWord2#'), always pivoting
--    on a variable with the fewest rows (a 'Set' used as a lazy priority queue), fraction-free updates, pivot
--    rows dropped after use. X's variable is never a pivot: X is determined iff a row {X: c} remains.
-- parse must return a fully 'NFData' value; part1/part2 return the answer already formatted.
module Solution (Input, Manual (..), parse, part1, part2, resolve, solve, nameId) where

import Control.DeepSeq (NFData (..))
import Control.Monad (forM_, when)
import Control.Monad.ST (ST, runST)
import Data.Array.Base (unsafeAt, unsafeRead, unsafeWrite)
import Data.Array.ST (STArray, STUArray, newArray, newListArray, readArray, writeArray)
import Data.Array.Unboxed (UArray, listArray)
import Data.Bits (shiftL, shiftR, (.&.), (.|.))
import qualified Data.ByteString.Char8 as BS
import qualified Data.IntMap.Strict as IM
import qualified Data.IntSet as IS
import Data.List (foldl')
import Data.Maybe (fromMaybe)
import qualified Data.Set as Set
import Data.STRef.Strict (modifySTRef', newSTRef, readSTRef, writeSTRef)
import GHC.Exts (Word (W#), timesWord2#)

-- | kind: 0 = at, 1 = offset, 2 = between
data Manual = Manual
  { ids :: !(IM.IntMap Int) -- packed name -> id
  , names :: !Int
  , kinds, targets, as, bs, xs, ys :: !(UArray Int Int)
  , rules :: !Int
  }

type Input = Manual

instance NFData Manual where
  rnf m = ids m `seq` kinds m `seq` targets m `seq` as m `seq` bs m `seq` xs m `seq` ys m `seq` ()

pack :: BS.ByteString -> Int
pack s
  | BS.null s || BS.length s > 13 || BS.any (\c -> c < 'A' || c > 'Z') s = error ("bad name " ++ BS.unpack s)
  | otherwise = BS.foldl' (\k c -> k * 27 + fromEnum c - 64) 0 s

nameId :: Manual -> String -> Maybe Int
nameId m s = IM.lookup (pack (BS.pack s)) (ids m)

int :: BS.ByteString -> Int
int s = case BS.readInt (if BS.take 1 s == BS.pack "+" then BS.drop 1 s else s) of
  Just (v, r) | BS.null r -> v
  _ -> error ("bad number " ++ BS.unpack s)

pair :: BS.ByteString -> (Int, Int)
pair s = let (a, b) = BS.break (== ',') s in (int a, int (BS.drop 1 b))

parse :: BS.ByteString -> Input
parse text = Manual table count (arr ks) (arr ts) (arr aa) (arr bb) (arr xx) (arr yy) n
  where
    rows = [w | l <- BS.lines text, let w = BS.words l, not (null w)]
    n = length rows
    arr l = listArray (0, n - 1) l :: UArray Int Int
    (table, count, rs) = foldl' step (IM.empty, 0, []) rows
    idOf (!t, !c) nm = let !k = pack nm in case IM.lookup k t of
      Just i -> ((t, c), i)
      Nothing -> ((IM.insert k c t, c + 1), c)
    step (!t0, !c0, acc) w = case w of
      [tn, _, at, p] | at == BS.pack "at" -> let ((t1, c1), ti) = idOf (t0, c0) tn; (x, y) = pair p in ti `seq` x `seq` y `seq` (t1, c1, (0, ti, -1, -1, x, y) : acc)
      [tn, _, d, _, an] -> let ((t1, c1), ti) = idOf (t0, c0) tn; ((t2, c2), ai) = idOf (t1, c1) an; (x, y) = pair d in ti `seq` ai `seq` x `seq` y `seq` (t2, c2, (1, ti, ai, -1, x, y) : acc)
      [tn, _, _, an, _, bn] -> let ((t1, c1), ti) = idOf (t0, c0) tn; ((t2, c2), ai) = idOf (t1, c1) an; ((t3, c3), bi) = idOf (t2, c2) bn in ti `seq` ai `seq` bi `seq` (t3, c3, (2, ti, ai, bi, 0, 0) : acc)
      _ -> error ("unexpected line " ++ show w)
    ordered = reverse rs
    ks = [k | (k, _, _, _, _, _) <- ordered]
    ts = [t | (_, t, _, _, _, _) <- ordered]
    aa = [a | (_, _, a, _, _, _) <- ordered]
    bb = [b | (_, _, _, b, _, _) <- ordered]
    xx = [x | (_, _, _, _, x, _) <- ordered]
    yy = [y | (_, _, _, _, _, y) <- ordered]

-- | Forward worklist: (placed?, x, y) for every id.
resolve :: Manual -> IM.IntMap (Int, Int)
resolve m = runST $ do
  let n = names m
      r = rules m
      k i = kinds m `unsafeAt` i
      a i = as m `unsafeAt` i
      b i = bs m `unsafeAt` i
      deps i = case k i of
        0 -> []
        1 -> [a i]
        _ -> if a i == b i then [a i] else [a i, b i]
  start <- newArray (0, n + 1) 0 :: ST s (STUArray s Int Int)
  pending <- newArray (0, max 0 (r - 1)) 0 :: ST s (STUArray s Int Int)
  queue <- newArray (0, max 0 (r - 1)) 0 :: ST s (STUArray s Int Int)
  qn <- newSTRef (0 :: Int)
  forM_ [0 .. r - 1] $ \i -> do
    let ds = deps i
    forM_ ds $ \d -> unsafeRead start (d + 2) >>= unsafeWrite start (d + 2) . (+ 1)
    unsafeWrite pending i (length ds)
    when (null ds) $ do
      q <- readSTRef qn
      unsafeWrite queue q i
      writeSTRef qn (q + 1)
  forM_ [0 .. n - 1] $ \v -> do
    p <- unsafeRead start (v + 1)
    c <- unsafeRead start (v + 2)
    unsafeWrite start (v + 2) (p + c)
  total <- unsafeRead start (n + 1)
  waiting <- newArray (0, max 0 (total - 1)) 0 :: ST s (STUArray s Int Int)
  forM_ [0 .. r - 1] $ \i -> forM_ (deps i) $ \d -> do
    s <- unsafeRead start (d + 1)
    unsafeWrite waiting s i
    unsafeWrite start (d + 1) (s + 1)
  known <- newArray (0, max 0 (n - 1)) False :: ST s (STUArray s Int Bool)
  px <- newArray (0, max 0 (n - 1)) 0 :: ST s (STUArray s Int Int)
  py <- newArray (0, max 0 (n - 1)) 0 :: ST s (STUArray s Int Int)
  let loop !qi = do
        q <- readSTRef qn
        when (qi < q) $ do
          i <- unsafeRead queue qi
          let t = targets m `unsafeAt` i
          kn <- unsafeRead known t
          when (not kn) $ do
            (x, y) <- case k i of
              0 -> pure (xs m `unsafeAt` i, ys m `unsafeAt` i)
              1 -> do
                ax <- unsafeRead px (a i)
                ay <- unsafeRead py (a i)
                pure (ax + xs m `unsafeAt` i, ay + ys m `unsafeAt` i)
              _ -> do
                ax <- unsafeRead px (a i)
                ay <- unsafeRead py (a i)
                bx <- unsafeRead px (b i)
                by <- unsafeRead py (b i)
                pure ((ax + bx) `div` 2, (ay + by) `div` 2)
            unsafeWrite px t x
            unsafeWrite py t y
            unsafeWrite known t True
            s0 <- unsafeRead start t
            s1 <- unsafeRead start (t + 1)
            forM_ [s0 .. s1 - 1] $ \j -> do
              w <- unsafeRead waiting j
              c <- unsafeRead pending w
              unsafeWrite pending w (c - 1)
              when (c == 1) $ do
                qq <- readSTRef qn
                unsafeWrite queue qq w
                writeSTRef qn (qq + 1)
          loop (qi + 1)
  loop 0
  placed <- mapM
    ( \v -> do
        kn <- unsafeRead known v
        if kn then (\x y -> [(v, (x, y))]) <$> unsafeRead px v <*> unsafeRead py v else pure []
    )
    [0 .. n - 1]
  pure (IM.fromDistinctAscList (concat placed))

part1 :: Input -> String
part1 m = case nameId m "SHOVEL" >>= (`IM.lookup` resolve m) of
  Just (x, y) -> show x ++ "," ++ show y
  Nothing -> error "SHOVEL cannot be placed"

p61 :: Word
p61 = (1 `shiftL` 61) - 1

mulmod :: Word -> Word -> Word
mulmod (W# a) (W# b) = case timesWord2# a b of
  (# hi, lo #) ->
    let r = (W# lo .&. p61) + ((W# lo `shiftR` 61) .|. (W# hi `shiftL` 3))
     in if r >= p61 then r - p61 else r

submod :: Word -> Word -> Word
submod a b = if a >= b then a - b else a + p61 - b

modp :: Int -> Word
modp v = fromIntegral (v `mod` fromIntegral p61)

powmod :: Word -> Word -> Word
powmod _ 0 = 1
powmod a e = let h = powmod (mulmod a a) (e `shiftR` 1) in if odd e then mulmod a h else h

symmetric :: Word -> Int
symmetric v
  | abs s > 1 `shiftL` 52 = error "position is not an integer"
  | otherwise = s
  where
    s = if v > p61 `div` 2 then negate (fromIntegral (p61 - v)) else fromIntegral v

data Row = Row !(IM.IntMap Word) !Word !Word

solve :: Manual -> Int -> Maybe (Int, Int)
solve m target = runST $ do
  let n = names m
      origin = n
      r = rules m
      k i = kinds m `unsafeAt` i
  parent <- newListArray (0, n) [0 .. n] :: ST s (STUArray s Int Int)
  px <- newArray (0, n) 0 :: ST s (STUArray s Int Int)
  py <- newArray (0, n) 0 :: ST s (STUArray s Int Int)
  let find v = do
        p <- unsafeRead parent v
        if p == v
          then pure v
          else do
            root <- find p
            when (p /= root) $ do
              ox <- unsafeRead px p
              oy <- unsafeRead py p
              unsafeRead px v >>= unsafeWrite px v . (+ ox)
              unsafeRead py v >>= unsafeWrite py v . (+ oy)
              unsafeWrite parent v root
            pure root
  forM_ [0 .. r - 1] $ \i -> when (k i /= 2) $ do
    let t = targets m `unsafeAt` i
        a = if k i == 0 then origin else as m `unsafeAt` i
    rt <- find t
    ra <- find a
    when (rt /= ra) $ do
      unsafeWrite parent rt ra
      pa <- unsafeRead px a
      pt <- unsafeRead px t
      unsafeWrite px rt (pa + xs m `unsafeAt` i - pt)
      qa <- unsafeRead py a
      qt <- unsafeRead py t
      unsafeWrite py rt (qa + ys m `unsafeAt` i - qt)
  ro <- find origin
  vox <- negate <$> unsafeRead px origin
  voy <- negate <$> unsafeRead py origin
  rx <- find target
  tx <- unsafeRead px target
  ty <- unsafeRead py target
  if rx == ro
    then pure (Just (vox + tx, voy + ty))
    else do
      -- rows over component roots (keys = root ids); the origin's component is known
      rowsL <- sequence
        [ do
            let nodes = [(targets m `unsafeAt` i, 2), (as m `unsafeAt` i, -1), (bs m `unsafeAt` i, -1)]
            terms <- mapM (\(v, c) -> do root <- find v; ox <- unsafeRead px v; oy <- unsafeRead py v; pure (root, c, ox, oy)) nodes
            let bx = negate (sum [c * ox + (if root == ro then c * vox else 0) | (root, c, ox, _) <- terms])
                by = negate (sum [c * oy + (if root == ro then c * voy else 0) | (root, c, _, oy) <- terms])
                coefs = IM.filter (/= 0) (IM.fromListWith (+) [(root, c) | (root, c, _, _) <- terms, root /= ro])
            pure (Row (IM.map modp coefs) (modp bx) (modp by))
        | i <- [0 .. r - 1], k i == 2
        ]
      let nrows = length rowsL
          occ0 = IM.fromListWith IS.union [(v, IS.singleton i) | (i, Row cs _ _) <- zip [0 ..] rowsL, v <- IM.keys cs]
      if not (IM.member rx occ0)
        then pure Nothing
        else do
          rows <- newListArray (0, max 0 (nrows - 1)) rowsL :: ST s (STArray s Int Row)
          occR <- newSTRef occ0
          let heap0 = Set.fromList [(IS.size s, v) | (v, s) <- IM.toList occ0, v /= rx]
              loop heap = case Set.minView heap of
                Nothing -> pure ()
                Just ((c, v), heap') -> do
                  occ <- readSTRef occR
                  case IM.lookup v occ of
                    Just s | IS.size s == c -> do
                      modifySTRef' occR (IM.delete v)
                      if c == 0 then loop heap' else do
                        lens <- mapM (\i -> (\(Row cs _ _) -> (IM.size cs, i)) <$> readArray rows i) (IS.toList s)
                        let (_, piv) = minimum lens
                        Row rc rbx rby <- readArray rows piv
                        let a = rc IM.! v
                        heapR <- newSTRef heap'
                        let bump var = when (var /= rx) $ do
                              o <- readSTRef occR
                              forM_ (IM.lookup var o) $ \sv -> modifySTRef' heapR (Set.insert (IS.size sv, var))
                        forM_ (IS.toList (IS.delete piv s)) $ \i -> do
                          Row ec ebx eby <- readArray rows i
                          let bc = ec IM.! v
                              scaled = IM.map (`mulmod` a) (IM.delete v ec)
                              sub = IM.map (\cr -> mulmod bc cr) (IM.delete v rc)
                              merged = IM.mergeWithKey (\_ e d -> let z = submod e d in if z == 0 then Nothing else Just z) id (IM.map (\d -> p61 - d)) scaled sub
                              gone = IM.keys (IM.difference scaled merged)
                              added = IM.keys (IM.difference merged scaled)
                          writeArray rows i (Row merged (submod (mulmod ebx a) (mulmod bc rbx)) (submod (mulmod eby a) (mulmod bc rby)))
                          forM_ gone $ \var -> modifySTRef' occR (IM.adjust (IS.delete i) var) >> bump var
                          forM_ added $ \var -> modifySTRef' occR (IM.adjust (IS.insert i) var) >> bump var
                        forM_ (IM.keys (IM.delete v rc)) $ \var -> modifySTRef' occR (IM.adjust (IS.delete piv) var) >> bump var
                        writeArray rows piv (Row IM.empty 0 0)
                        readSTRef heapR >>= loop
                    _ -> loop heap'
          loop heap0
          final <- mapM (readArray rows) [0 .. nrows - 1]
          pure $ case [(c, bx, by) | Row cs bx by <- final, [(var, c)] <- [IM.toList cs], var == rx] of
            (c, bx, by) : _ ->
              let inv = powmod c (p61 - 2)
               in Just (symmetric (mulmod bx inv) + tx, symmetric (mulmod by inv) + ty)
            [] -> Nothing

part2 :: Input -> String
part2 m = case nameId m "X" >>= solve m of
  Just (x, y) -> show x ++ "," ++ show y
  Nothing -> error "X is not determined"
