{-# LANGUAGE BangPatterns #-}
-- | Day 7: part 1 resolves locations forwards in dependency order (a worklist); part 2 treats every instruction as a
-- linear equation and solves the whole system exactly (sparse Gauss-Jordan elimination over 'Rational').
module Solution (Input, Manual (..), parse, part1, part2, resolve) where

import Control.DeepSeq (NFData (..))
import Data.Array (Array, listArray, (!))
import qualified Data.IntMap.Strict as IM
import Data.List (foldl')
import qualified Data.Map.Strict as M
import Data.Ratio (denominator, numerator)
import Data.Sequence (Seq (..), (|>))
import qualified Data.Sequence as Seq

data Kind = At !Int !Int | Offset !Int !Int !Int | Between !Int !Int

data Rule = Rule {target :: !Int, kind :: !Kind}

-- | Location name -> dense id (first-seen order), and every instruction.
data Manual = Manual {ids :: !(M.Map String Int), rules :: ![Rule]}

instance NFData Kind where rnf k = k `seq` ()
instance NFData Rule where rnf (Rule t k) = t `seq` rnf k
instance NFData Manual where rnf (Manual i r) = rnf i `seq` rnf r

type Input = Manual

parse :: String -> Input
parse text = Manual names (reverse rs)
  where
    (names, rs) = foldl' line (M.empty, []) (map words (lines text))
    loc m name = case M.lookup name m of
      Just i -> (m, i)
      Nothing -> let i = M.size m in (M.insert name i m, i)
    line acc [] = acc
    line (m, acc) (t : "is" : rest) =
      let (m1, ti) = loc m t
       in case rest of
            ["at", p] -> let (x, y) = point p in (m1, Rule ti (At x y) : acc)
            [d, "from", a] -> let (m2, ai) = loc m1 a; (dx, dy) = point d in (m2, Rule ti (Offset ai dx dy) : acc)
            ["between", a, "and", b] -> let (m2, ai) = loc m1 a; (m3, bi) = loc m2 b in (m3, Rule ti (Between ai bi) : acc)
            _ -> error ("unexpected line: " ++ unwords (t : rest))
    line _ ws = error ("unexpected line: " ++ unwords ws)
    point s = let (x, _ : y) = break (== ',') s in (int x, int y)
    int ('+' : s) = read s -- 'read' does not accept a leading '+'
    int s = read s

deps :: Rule -> [Int]
deps (Rule _ k) = case k of
  At _ _ -> []
  Offset a _ _ -> [a]
  Between a b | a == b -> [a] | otherwise -> [a, b]

-- | A rule fires once all its references are known; the first rule to fire fixes its target.
resolve :: Manual -> IM.IntMap (Int, Int)
resolve m = go pending0 (Seq.fromList [r | (r, rule) <- indexed, null (deps rule)]) IM.empty
  where
    indexed = zip [0 ..] (rules m)
    ruleAt = listArray (0, length indexed - 1) (rules m) :: Array Int Rule
    pending0 = IM.fromList [(r, length (deps rule)) | (r, rule) <- indexed]
    waiting = IM.fromListWith (flip (++)) [(d, [r]) | (r, rule) <- indexed, d <- deps rule]
    go _ Empty pos = pos
    go pending (r :<| ready) pos
      | IM.member t pos = go pending ready pos
      | otherwise =
          let pos' = IM.insert t value pos
              (pending', ready') = foldl' release (pending, ready) (IM.findWithDefault [] t waiting)
           in go pending' ready' pos'
      where
        Rule t k = ruleAt ! r
        value = case k of
          At x y -> (x, y)
          Offset a dx dy -> let (ax, ay) = pos IM.! a in (ax + dx, ay + dy)
          Between a b -> let (ax, ay) = pos IM.! a; (bx, by) = pos IM.! b in ((ax + bx) `quot` 2, (ay + by) `quot` 2)
        release (p, q) next =
          let c = p IM.! next - 1 in (IM.insert next c p, if c == 0 then q |> next else q)

part1 :: Input -> String
part1 m = let (x, y) = resolve m IM.! (ids m M.! "SHOVEL") in show x ++ "," ++ show y

-- | sum(coef[loc] * pos[loc]) = (x, y), sparse and exact.
data Equation = Equation !(IM.IntMap Rational) !Rational !Rational

-- | e - f * o
minus :: Equation -> Rational -> Equation -> Equation
minus (Equation ce x y) f (Equation co ox oy) =
  Equation (IM.filter (/= 0) (IM.unionWith (+) ce (IM.map (negate . (* f)) co))) (x - f * ox) (y - f * oy)

equation :: Rule -> Equation
equation (Rule t k) = case k of
  At x y -> Equation (IM.singleton t 1) (fromIntegral x) (fromIntegral y)
  Offset a dx dy -> Equation (IM.fromListWith (+) [(t, 1), (a, -1)]) (fromIntegral dx) (fromIntegral dy)
  Between a b -> Equation (IM.filter (/= 0) (IM.fromListWith (+) [(t, 2), (a, -1), (b, -1)])) 0 0

-- | Fully reduced Gauss-Jordan elimination; rows with a single coefficient are uniquely determined locations.
solveAll :: Manual -> IM.IntMap (Rational, Rational)
solveAll m = IM.mapMaybe determined (foldl' addRule IM.empty (rules m))
  where
    determined (Equation c x y) = if IM.size c == 1 then Just (x, y) else Nothing
    addRule pivots rule =
      let e0@(Equation c0 _ _) = equation rule
          reduce e@(Equation c _ _) loc = maybe e (\f -> minus e f (pivots IM.! loc)) (IM.lookup loc c)
          e@(Equation c x y) = foldl' reduce e0 [loc | loc <- IM.keys c0, IM.member loc pivots]
       in case IM.lookupMin c of
            Nothing
              | x /= 0 || y /= 0 -> error "contradictory instructions"
              | otherwise -> pivots -- redundant
            Just (pivot, lead) ->
              let !row = Equation (IM.map (/ lead) c) (x / lead) (y / lead)
                  eliminate r@(Equation rc _ _) = maybe r (\g -> minus r g row) (IM.lookup pivot rc)
               in IM.insert pivot row (IM.map eliminate pivots)

part2 :: Input -> String
part2 m = case IM.lookup (ids m M.! "X") (solveAll m) of
  Just (x, y) | denominator x == 1 && denominator y == 1 -> show (numerator x) ++ "," ++ show (numerator y)
  _ -> error "X cannot be located on whole-number coordinates"
