-- | Day 6: untangle the wiring graph into its square grid with two breadth-first searches from adjacent corners.
module Solution (Input, Wiring, parse, part1, part2, place) where

import Control.DeepSeq (NFData (..))
import qualified Data.IntMap.Strict as IM
import Data.List (find, foldl')
import Data.Maybe (fromJust)
import Data.Sequence (Seq (..), (|>))
import qualified Data.Sequence as Seq

-- | Neighbours of every light, and every light id in first-seen order.
data Wiring = Wiring {adjacent :: !(IM.IntMap [Int]), ids :: ![Int]}

instance NFData Wiring where
  rnf (Wiring a i) = rnf a `seq` rnf i

type Input = Wiring

anchors :: [(Int, Int, Int)]
anchors = [(1, 47, 30), (2, 29, 59), (3, 56, 35)] -- (light id, x, y) from the statement

targetId :: Int
targetId = 2026

parse :: String -> Input
parse text = Wiring (IM.map reverse adj) (reverse seen)
  where
    edges = [(a, b) | line <- lines text, (h, '-' : t) <- [break (== '-') line], let a = read h, b <- map read (splitOn t)]
    (adj, seen) = foldl' link (IM.empty, []) (concat [[(a, b), (b, a)] | (a, b) <- edges])
    link (m, order) (a, b) = case IM.lookup a m of
      Nothing -> (IM.insert a [b] m, a : order)
      Just ns | b `elem` ns -> (m, order)
              | otherwise -> (IM.insert a (b : ns) m, order)
    splitOn s = case break (== ',') s of
      (x, []) -> [x]
      (x, _ : rest) -> x : splitOn rest

distances :: Wiring -> Int -> IM.IntMap Int
distances w start = go (IM.singleton start 0) (Seq.singleton start)
  where
    go dist Empty = dist
    go dist (v :<| queue) =
      let d = dist IM.! v
          new = [n | n <- adjacent w IM.! v, not (IM.member n dist)]
       in go (foldl' (\m n -> IM.insert n (d + 1) m) dist new) (foldl' (|>) queue new)

-- | Light id -> (row, col): graph distance from a corner is the Manhattan distance.
untangle :: Wiring -> (Int, IM.IntMap (Int, Int))
untangle w = (n, IM.fromList [(i, cell i) | i <- ids w])
  where
    n = round (sqrt (fromIntegral (length (ids w)) :: Double))
    corners = [i | i <- ids w, length (adjacent w IM.! i) == 2]
    a = fromJust (find (const True) corners)
    fromA = distances w a
    b = fromJust (find (\c -> fromA IM.! c == n - 1) corners)
    fromB = distances w b
    cell i = let (da, db) = (fromA IM.! i, fromB IM.! i) in ((da + db - (n - 1)) `div` 2, (da - db + (n - 1)) `div` 2)

part1 :: Input -> String
part1 w = show (fst (fromJust (find ((== (n `div` 2, n `div` 2)) . snd) (IM.toList pos))))
  where (n, pos) = untangle w

-- | Try the 8 rotations/reflections; the spacing is fixed by the first two anchors and must fit all of them.
place :: Wiring -> [(Int, Int, Int)] -> Int -> (Int, Int)
place w as@((oid, ox, oy) : (aid, ax, ay) : _) light =
  case [o | o <- orientations, fitsAll o] of
    (o : _) -> let s = spacing o; (tx, ty) = offset o light in (ox + s * tx, oy + s * ty)
    [] -> error "no orientation matches the anchors"
  where
    (_, pos) = untangle w
    (r0, c0) = pos IM.! oid
    orientations = [(swap, sx, sy) | swap <- [False, True], sx <- [1, -1], sy <- [1, -1]]
    offset (swap, sx, sy) i =
      let (r, c) = pos IM.! i; (dr, dc) = (r - r0, c - c0)
       in if swap then (sx * dc, sy * dr) else (sx * dr, sy * dc)
    spacing o = let (ux, uy) = offset o aid in if ux /= 0 then (ax - ox) `quot` ux else (ay - oy) `quot` uy
    fitsAll o =
      spacing o > 0 && and [(ox + spacing o * px, oy + spacing o * py) == (x, y) | (i, x, y) <- as, let (px, py) = offset o i]
place _ _ _ = error "need at least two anchors"

part2 :: Input -> String
part2 w = let (x, y) = place w anchors targetId in show x ++ "," ++ show y
