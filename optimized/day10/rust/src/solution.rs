//! Day 10 (optimized set): Icy Expanse.
//!
//! Part 1: every robot sits alone in its own walled-off maze, so the robot -> shelter assignment falls apart into one
//! choice per maze: the BFS distance from the robot to the nearest shelter of its component (validated; a region where
//! two robots share a component uses the general subset DP).
//!
//! Part 2: A* over the joint state (one tile per robot packed into a 64-bit key) with a bucket queue, an
//! open-addressing hash table and stronger pair bounds than the baseline:
//! * pairs where one maze fits a 64-tile bounding box: exact pair distances by a layered reverse BFS in which the set of
//!   positions of the small maze is one `u64` per tile of the other maze (a predecessor step is a shift plus masks);
//! * pairs of large tree mazes with one shelter: the shortest common supersequence (SCS) of the two robots' remaining
//!   paths from the tiles where their own paths join the start paths, from a bit-parallel LCS (Allison-Dix). Every
//!   broadcast sequence contains each robot's tree path as a subsequence, so this is a lower bound;
//! * only the 16 pairs with the largest bound at the start are kept.

/// One region: a flat grid with a one-tile wall border (stride = width + 2).
#[derive(Debug, Clone)]
pub struct Region {
    pub stride: usize,
    pub open: Vec<u8>,
    pub shelter: Vec<u8>,
    pub robots: Vec<u32>,
}

pub type Input = Vec<Region>;

const NONE: u16 = u16::MAX;
const MAX_PAIRS: usize = 16;

fn add_region(out: &mut Input, rows: &[&[u8]]) {
    if rows.is_empty() {
        return;
    }
    let width = rows.iter().map(|r| r.len()).max().unwrap_or(0);
    let stride = width + 2;
    let n = stride * (rows.len() + 2);
    let (mut open, mut shelter, mut robots) = (vec![0u8; n], vec![0u8; n], Vec::new());
    for (y, row) in rows.iter().enumerate() {
        let base = (y + 1) * stride + 1;
        for (x, &ch) in row.iter().enumerate() {
            open[base + x] = (ch != b'#') as u8;
            shelter[base + x] = (ch == b'S') as u8;
            if ch == b'@' {
                robots.push((base + x) as u32);
            }
        }
    }
    out.push(Region { stride, open, shelter, robots });
}

pub fn parse(data: &[u8]) -> Input {
    let mut out = Vec::new();
    let mut rows: Vec<&[u8]> = Vec::new();
    for line in data.split(|&b| b == b'\n') {
        let line = line.trim_ascii_end();
        if line.is_empty() {
            add_region(&mut out, &rows);
            rows.clear();
        } else {
            rows.push(line);
        }
    }
    add_region(&mut out, &rows);
    out
}

fn deltas(r: &Region) -> [isize; 4] {
    let s = r.stride as isize;
    [-s, s, -1, 1]
}

// ------------------------------------------------------------------------------------------------ part 1

/// General path: BFS distances of every robot and the minimum assignment over subsets of shelters.
pub fn region_cost_generic(r: &Region) -> i64 {
    let shelters: Vec<usize> = (0..r.shelter.len()).filter(|&i| r.shelter[i] != 0).collect();
    let delta = deltas(r);
    let cost: Vec<Vec<i64>> = r
        .robots
        .iter()
        .map(|&robot| {
            let mut dist = vec![-1i64; r.open.len()];
            dist[robot as usize] = 0;
            let mut q = vec![robot as usize];
            let mut h = 0;
            while h < q.len() {
                let c = q[h];
                h += 1;
                for d in delta {
                    let nb = (c as isize + d) as usize;
                    if r.open[nb] != 0 && dist[nb] < 0 {
                        dist[nb] = dist[c] + 1;
                        q.push(nb);
                    }
                }
            }
            shelters.iter().map(|&s| dist[s]).collect()
        })
        .collect();
    let (k, s) = (r.robots.len(), shelters.len());
    let mut best = vec![i64::MAX; 1 << s];
    best[0] = 0;
    let mut result = i64::MAX;
    for m in 0..best.len() {
        if best[m] == i64::MAX {
            continue;
        }
        let i = m.count_ones() as usize;
        if i == k {
            result = result.min(best[m]);
            continue;
        }
        for j in 0..s {
            if m >> j & 1 == 0 && cost[i][j] >= 0 {
                best[m | 1 << j] = best[m | 1 << j].min(best[m] + cost[i][j]);
            }
        }
    }
    result
}

/// Fast path: one full branch-free BFS per robot (walls are pre-marked as seen); a robot found already seen shares
/// its component with an earlier robot and sends the region to the general path.
pub fn region_cost(r: &Region) -> i64 {
    let delta = deltas(r);
    let mut seen: Vec<u8> = r.open.iter().map(|&o| o ^ 1).collect();
    let mut queue = vec![0u32; r.open.len() + 4];
    let mut total = 0i64;
    for &robot in &r.robots {
        if seen[robot as usize] != 0 {
            return region_cost_generic(r);
        }
        seen[robot as usize] = 1;
        queue[0] = robot;
        let (mut head, mut tail) = (0usize, 1usize);
        let mut nearest = -1i64;
        let mut depth = 0i64;
        while head < tail {
            let end = tail;
            while head < end {
                let c = queue[head] as usize;
                head += 1;
                if nearest < 0 && r.shelter[c] != 0 {
                    nearest = depth;
                }
                for d in delta {
                    let nb = (c as isize + d) as usize;
                    queue[tail] = nb as u32;
                    tail += (seen[nb] ^ 1) as usize;
                    seen[nb] = 1;
                }
            }
            depth += 1;
        }
        if nearest < 0 {
            return region_cost_generic(r);
        }
        total += nearest;
    }
    total
}

pub fn part1(input: &Input) -> i64 {
    input.iter().map(region_cost).product()
}

// ------------------------------------------------------------------------------------------------ mazes

#[derive(Default)]
struct Maze {
    n: usize,
    start: usize,
    scs_ok: bool,
    mv: Vec<u16>,
    d1: Vec<u16>,
    box_ok: bool,
    bit: Vec<u8>,
    cells: u64,
    goals: u64,
    can: [u64; 4],
    delta: [i32; 4],
    rev: Vec<u8>,
    jlen: Vec<u16>,
}

/// Mazes of all robots in BFS order from the shelters (parents first); None if two robots share a component.
fn build_mazes(r: &Region) -> Option<Vec<Maze>> {
    let delta = deltas(r);
    let mut owner = vec![u32::MAX; r.open.len()];
    let mut loc = vec![u32::MAX; r.open.len()];
    let mut out = Vec::with_capacity(r.robots.len());
    let (mut comp, mut order, mut par, mut pdir) = (Vec::new(), Vec::new(), Vec::new(), Vec::new());
    for (k, &robot) in r.robots.iter().enumerate() {
        let robot = robot as usize;
        if owner[robot] != u32::MAX {
            return None;
        }
        comp.clear();
        comp.push(robot);
        owner[robot] = k as u32;
        order.clear();
        let mut edges2 = 0usize;
        let mut h = 0;
        while h < comp.len() {
            let c = comp[h];
            h += 1;
            if r.shelter[c] != 0 {
                order.push(c);
            }
            for d in delta {
                let nb = (c as isize + d) as usize;
                edges2 += r.open[nb] as usize;
                if r.open[nb] != 0 && owner[nb] == u32::MAX {
                    owner[nb] = k as u32;
                    comp.push(nb);
                }
            }
        }
        assert!(!order.is_empty(), "a robot cannot reach any shelter");
        let n = comp.len();
        if n > 0xFFFF {
            return None;
        }
        let mut m = Maze { n, scs_ok: order.len() == 1 && edges2 / 2 + 1 == n, ..Default::default() };
        m.d1 = vec![0; n];
        par.clear();
        par.resize(n, u32::MAX);
        pdir.clear();
        pdir.resize(n, 0u8);
        for (i, &c) in order.iter().enumerate() {
            loc[c] = i as u32;
        }
        let mut h = 0;
        while h < order.len() {
            let c = order[h];
            for d in 0..4 {
                let nb = (c as isize + delta[d]) as usize;
                if r.open[nb] == 0 || loc[nb] != u32::MAX {
                    continue;
                }
                let y = order.len();
                loc[nb] = y as u32;
                order.push(nb);
                m.d1[y] = m.d1[h] + 1;
                par[y] = h as u32;
                pdir[y] = (d ^ 1) as u8;
            }
            h += 1;
        }
        m.start = loc[robot] as usize;
        m.mv = vec![0; 4 * n];
        for x in 0..n {
            for d in 0..4 {
                let nb = (order[x] as isize + delta[d]) as usize;
                m.mv[x * 4 + d] = if r.open[nb] != 0 { loc[nb] as u16 } else { x as u16 };
            }
        }
        if n <= 64 {
            let rows = order.iter().map(|&c| c / r.stride);
            let cols = order.iter().map(|&c| c % r.stride);
            let (min_r, max_r) = (rows.clone().min().unwrap(), rows.max().unwrap());
            let (min_c, max_c) = (cols.clone().min().unwrap(), cols.max().unwrap());
            let (bw, bh) = (max_c - min_c + 1, max_r - min_r + 1);
            if bw * bh <= 64 {
                m.box_ok = true;
                m.delta = [-(bw as i32), bw as i32, -1, 1];
                m.bit = order.iter().map(|&c| ((c / r.stride - min_r) * bw + c % r.stride - min_c) as u8).collect();
                for x in 0..n {
                    let b = 1u64 << m.bit[x];
                    m.cells |= b;
                    if m.d1[x] == 0 {
                        m.goals |= b;
                    }
                    for d in 0..4 {
                        if m.mv[x * 4 + d] as usize != x {
                            m.can[d] |= b;
                        }
                    }
                }
            }
        }
        if m.scs_ok {
            let len = m.d1[m.start] as usize;
            m.rev = vec![0; len];
            let mut on_path = vec![false; n];
            let mut c = m.start as u32;
            while c != u32::MAX {
                on_path[c as usize] = true;
                let dc = m.d1[c as usize] as usize;
                if dc > 0 {
                    m.rev[dc - 1] = pdir[c as usize];
                }
                c = par[c as usize];
            }
            m.jlen = vec![0; n];
            for x in 0..n {
                m.jlen[x] = if on_path[x] { m.d1[x] } else { m.jlen[par[x] as usize] };
            }
        }
        for &c in &order {
            loc[c] = u32::MAX;
        }
        out.push(m);
    }
    Some(out)
}

// ------------------------------------------------------------------------------------------------ pair bounds

/// Exact pair distances, table[x * 64 + b.bit[y]], by a layered reverse BFS with one u64 of b positions per a tile.
fn exact_pair(a: &Maze, b: &Maze) -> Vec<u16> {
    let mut dist = vec![NONE; a.n * 64];
    let mut seen = vec![0u64; a.n];
    let mut front = vec![0u64; a.n];
    let mut next = vec![0u64; a.n];
    for x in (0..a.n).take_while(|&x| a.d1[x] == 0) {
        seen[x] = b.goals;
        front[x] = b.goals;
    }
    let stay: [u64; 4] = std::array::from_fn(|d| b.cells & !b.can[d]);
    let mut level = 0u16;
    loop {
        for x in 0..a.n {
            let mut m = front[x];
            while m != 0 {
                dist[x * 64 + m.trailing_zeros() as usize] = level;
                m &= m - 1;
            }
        }
        next.fill(0);
        for d in 0..4 {
            let (sh, can, st) = (b.delta[d], b.can[d], stay[d]);
            for px in 0..a.n {
                let m = front[a.mv[px * 4 + d] as usize];
                let moved = if sh > 0 { m >> sh } else { m << -sh };
                next[px] |= (moved & can) | (m & st);
            }
        }
        let mut any = false;
        for x in 0..a.n {
            next[x] &= !seen[x];
            seen[x] |= next[x];
            any |= next[x] != 0;
        }
        if !any {
            break;
        }
        std::mem::swap(&mut front, &mut next);
        level += 1;
    }
    dist
}

/// Bit-parallel LCS of b's reversed path string against every prefix of a's; zeros[t * (w + 1) + k] counts zero bits
/// of row t below word k, so lcs(t, len) = zero bits of row t below bit len.
struct PathScs {
    words: usize,
    rows: Vec<u64>,
    zeros: Vec<u16>,
}

impl PathScs {
    fn new(a: &Maze, b: &Maze) -> Self {
        let words = b.rev.len() / 64 + 1;
        let mut matches = [vec![0u64; words], vec![0u64; words], vec![0u64; words], vec![0u64; words]];
        for (j, &c) in b.rev.iter().enumerate() {
            matches[c as usize][j >> 6] |= 1 << (j & 63);
        }
        let na = a.rev.len();
        let mut rows = vec![!0u64; (na + 1) * words];
        let mut zeros = vec![0u16; (na + 1) * (words + 1)];
        for t in 0..=na {
            if t > 0 {
                let (before, after) = rows.split_at_mut(t * words);
                let prev = &before[(t - 1) * words..];
                let mt = &matches[a.rev[t - 1] as usize];
                let mut carry = 0u64;
                for k in 0..words {
                    let u = prev[k] & mt[k];
                    let (s1, c1) = prev[k].overflowing_add(u);
                    let (s2, c2) = s1.overflowing_add(carry);
                    carry = (c1 | c2) as u64;
                    after[k] = s2 | (prev[k] & !u);
                }
            }
            let z = &mut zeros[t * (words + 1)..(t + 1) * (words + 1)];
            for k in 0..words {
                z[k + 1] = z[k] + (!rows[t * words + k]).count_ones() as u16;
            }
        }
        PathScs { words, rows, zeros }
    }

    #[inline]
    fn lcs(&self, t: usize, len: usize) -> i32 {
        let (k, rem) = (len >> 6, len & 63);
        let base = self.zeros[t * (self.words + 1) + k] as i32;
        if rem == 0 { base } else { base + (!self.rows[t * self.words + k] & ((1u64 << rem) - 1)).count_ones() as i32 }
    }
}

enum Bound {
    Exact(Vec<u16>),
    Scs(PathScs),
}

struct Pair {
    i: usize,
    j: usize,
    bound: Bound,
}

// ------------------------------------------------------------------------------------------------ A*

#[derive(Clone, Copy)]
struct Slot {
    key: u64,
    g: u64,
}

/// Open addressing, 64-bit key -> g (g == NONE marks an empty slot).
struct StateTable {
    slots: Vec<Slot>,
    mask: usize,
    shift: u32,
    size: usize,
}

impl StateTable {
    fn new(log: u32) -> Self {
        StateTable { slots: vec![Slot { key: 0, g: NONE as u64 }; 1 << log], mask: (1 << log) - 1, shift: 64 - log, size: 0 }
    }
    #[inline]
    fn home(&self, key: u64) -> usize {
        (key.wrapping_mul(0x9E37_79B9_7F4A_7C15) >> self.shift) as usize
    }
    #[inline]
    fn find(&self, key: u64) -> usize {
        let mut i = self.home(key);
        while self.slots[i].g != NONE as u64 && self.slots[i].key != key {
            i = (i + 1) & self.mask;
        }
        i
    }
    fn grow(&mut self) {
        let old = std::mem::replace(self, StateTable::new(64 - self.shift + 2));
        for s in old.slots.into_iter().filter(|s| s.g != NONE as u64) {
            let i = self.find(s.key);
            self.slots[i] = s;
            self.size += 1;
        }
    }
}

/// Fewest broadcast instructions after which every robot of the region sits in a shelter.
pub fn broadcast_cost(r: &Region, use_exact: bool) -> i64 {
    let Some(ms) = build_mazes(r) else { return broadcast_cost_generic(r) };
    let k = ms.len();
    if k == 0 {
        return 0;
    }
    if k > 64 {
        return broadcast_cost_generic(r);
    }
    let mut shift = [0u32; 64];
    let mut field = [0u64; 64];
    let mut bits = 0u32;
    for (i, m) in ms.iter().enumerate() {
        let w = (usize::BITS - (m.n - 1).leading_zeros()).max(1);
        shift[i] = bits;
        field[i] = (1u64 << w) - 1;
        bits += w;
    }
    if bits > 64 {
        return broadcast_cost_generic(r);
    }
    let mut pairs = Vec::new();
    for i in 0..k {
        for j in i + 1..k {
            if use_exact && (ms[i].box_ok || ms[j].box_ok) {
                let (a, b) = if !ms[j].box_ok || (ms[i].box_ok && ms[i].n > ms[j].n) { (j, i) } else { (i, j) };
                pairs.push(Pair { i: a, j: b, bound: Bound::Exact(exact_pair(&ms[a], &ms[b])) });
            } else if ms[i].scs_ok && ms[j].scs_ok {
                pairs.push(Pair { i, j, bound: Bound::Scs(PathScs::new(&ms[i], &ms[j])) });
            }
        }
    }
    let pair_bound = |p: &Pair, x: usize, y: usize| -> i32 {
        let (a, b) = (&ms[p.i], &ms[p.j]);
        match &p.bound {
            Bound::Exact(t) => {
                let v = t[x * 64 + b.bit[y] as usize];
                if v == NONE { -1 } else { v as i32 }
            }
            Bound::Scs(s) => {
                let (la, lb) = (a.jlen[x] as usize, b.jlen[y] as usize);
                ((la + lb) as i32 - s.lcs(la, lb)).max(a.d1[x] as i32).max(b.d1[y] as i32)
            }
        }
    };
    if pairs.len() > MAX_PAIRS {
        // the strongest pairs at the start prune almost as well as all of them, at a fraction of the cost per state
        let mut scored: Vec<(i32, usize, Pair)> = pairs
            .into_iter()
            .enumerate()
            .map(|(q, p)| (-pair_bound(&p, ms[p.i].start, ms[p.j].start), q, p))
            .collect();
        scored.sort_by_key(|&(v, q, _)| (v, q));
        pairs = scored.into_iter().take(MAX_PAIRS).map(|(_, _, p)| p).collect();
    }
    let mut covered = vec![false; k];
    for p in &pairs {
        covered[p.i] = true;
        covered[p.j] = true;
    }
    let singles = covered.contains(&false);
    let h = |s: &[u16; 64]| -> i32 {
        let mut best = 0;
        if singles {
            for i in 0..k {
                best = best.max(ms[i].d1[s[i] as usize] as i32);
            }
        }
        for p in &pairs {
            let v = pair_bound(p, s[p.i] as usize, s[p.j] as usize);
            if v < 0 {
                return -1;
            }
            best = best.max(v);
        }
        best
    };
    let mut pos = [0u16; 64];
    for i in 0..k {
        pos[i] = ms[i].start as u16;
    }
    let h0 = h(&pos);
    assert!(h0 >= 0, "the robots can never all be in shelters at once");
    let pack = |s: &[u16; 64]| (0..k).fold(0u64, |key, i| key | (s[i] as u64) << shift[i]);

    let cells: usize = ms.iter().map(|m| m.n).sum();
    let log = (usize::BITS - (cells * 64).leading_zeros()).clamp(10, 16);
    let mut seen = StateTable::new(log);
    let start_key = pack(&pos);
    let s0 = seen.find(start_key);
    seen.slots[s0] = Slot { key: start_key, g: 0 };
    seen.size = 1;
    // bucket queue over f - h0 (LIFO inside a bucket); children never go below the parent's bucket (pathmax)
    let mut buckets: Vec<Vec<(u64, u32)>> = vec![Vec::new(); 64];
    buckets[0].push((start_key, 0));
    let mut next = [0u16; 64];
    let mut f = 0;
    while f < buckets.len() {
        while let Some((key, g)) = buckets[f].pop() {
            if seen.slots[seen.find(key)].g < g as u64 {
                continue;
            }
            let mut done = true;
            for i in 0..k {
                pos[i] = ((key >> shift[i]) & field[i]) as u16;
                done &= ms[i].d1[pos[i] as usize] == 0;
            }
            if done {
                return g as i64;
            }
            let g1 = g + 1;
            let mut keys = [0u64; 4];
            for (d, slot) in keys.iter_mut().enumerate() {
                *slot = (0..k).fold(0u64, |acc, i| acc | (ms[i].mv[pos[i] as usize * 4 + d] as u64) << shift[i]);
            }
            for (d, &nkey) in keys.iter().enumerate() {
                let mut s = seen.find(nkey);
                let old = seen.slots[s].g;
                if old != NONE as u64 && old <= g1 as u64 {
                    continue;
                }
                for i in 0..k {
                    next[i] = ms[i].mv[pos[i] as usize * 4 + d];
                }
                let hv = h(&next);
                if hv < 0 {
                    continue;
                }
                if old == NONE as u64 {
                    if 2 * (seen.size + 1) > seen.mask + 1 {
                        seen.grow();
                        s = seen.find(nkey);
                    }
                    seen.size += 1;
                }
                seen.slots[s] = Slot { key: nkey, g: g1 as u64 };
                let fb = f.max((g1 as i32 + hv - h0) as usize);
                if fb >= buckets.len() {
                    buckets.resize(fb * 2, Vec::new());
                }
                buckets[fb].push((nkey, g1));
            }
        }
        f += 1;
    }
    panic!("the robots can never all be in shelters at once");
}

/// General path (more than 64 key bits, or two robots in one maze): vector states, single-robot bound; two robots
/// in one maze are rejected like in the baseline.
pub fn broadcast_cost_generic(r: &Region) -> i64 {
    use std::collections::HashMap;
    let ms = build_mazes(r).expect("two robots share one maze");
    let h = |s: &[u16]| s.iter().zip(&ms).map(|(&p, m)| m.d1[p as usize] as usize).max().unwrap_or(0);
    let start: Vec<u16> = ms.iter().map(|m| m.start as u16).collect();
    let mut best: HashMap<Vec<u16>, usize> = HashMap::from([(start.clone(), 0)]);
    let mut buckets: Vec<Vec<(Vec<u16>, usize)>> = vec![Vec::new(); h(&start) + 1];
    let h_start = h(&start);
    buckets[h_start].push((start, 0));
    let mut f = 0;
    while f < buckets.len() {
        while let Some((s, g)) = buckets[f].pop() {
            if best[&s] < g {
                continue;
            }
            if h(&s) == 0 {
                return g as i64;
            }
            for d in 0..4 {
                let n: Vec<u16> = s.iter().zip(&ms).map(|(&p, m)| m.mv[p as usize * 4 + d]).collect();
                if best.get(&n).is_some_and(|&old| old <= g + 1) {
                    continue;
                }
                best.insert(n.clone(), g + 1);
                let fb = g + 1 + h(&n);
                if fb >= buckets.len() {
                    buckets.resize(fb + 1, Vec::new());
                }
                buckets[fb].push((n, g + 1));
            }
        }
        f += 1;
    }
    panic!("the robots can never all be in shelters at once");
}

pub fn part2(input: &Input) -> i64 {
    input.iter().map(|r| broadcast_cost(r, true)).product()
}

#[cfg(test)]
mod tests {
    use super::*;

    const EXAMPLE: &[u8] = b"\
###################\n\
#@#...#@....#@....#\n\
#.#.#.#.###.#.#####\n\
#...#.#.#.#.#.#...#\n\
#.#####.#.#.#.#.#.#\n\
#....S#...#S#...#S#\n\
###################\n\
\n\
#########################\n\
#@..#.#@....#@..#.#@....#\n\
#.###.#.#####.#.#.#####.#\n\
#.....#.#...#.#.#.#.#...#\n\
#####.#.#.###.###.#.#.###\n\
#....S#....S#....S#....S#\n\
#########################\n\
\n\
#########################\n\
#@..#...#@....#.#@......#\n\
#.#.#.#.#.#####.#.#.#####\n\
#.#...#.#.#.....#.#.....#\n\
#.#######.#.###.#.#####.#\n\
#...#...#.#...#.#.#...#.#\n\
#.#.#.###.###.#.#.###.#.#\n\
#.#....S#.....#S#...#..S#\n\
#########################\n\
";

    #[test]
    fn part1_example() {
        let regions = parse(EXAMPLE);
        let costs: Vec<i64> = regions.iter().map(region_cost).collect();
        assert_eq!(costs, [28, 36, 48]);
        let generic: Vec<i64> = regions.iter().map(region_cost_generic).collect();
        assert_eq!(generic, [28, 36, 48]);
        assert_eq!(part1(&regions), 48384);
    }

    #[test]
    fn part2_example() {
        let regions = parse(EXAMPLE);
        let costs: Vec<i64> = regions.iter().map(|r| broadcast_cost(r, true)).collect();
        assert_eq!(costs, [21, 16, 34]);
        let scs: Vec<i64> = regions.iter().map(|r| broadcast_cost(r, false)).collect();
        assert_eq!(scs, [21, 16, 34]);
        let generic: Vec<i64> = regions.iter().map(broadcast_cost_generic).collect();
        assert_eq!(generic, [21, 16, 34]);
        assert_eq!(part2(&regions), 21 * 16 * 34);
    }

    #[test]
    fn crlf_and_shared_maze() {
        let crlf: Vec<u8> = EXAMPLE.iter().flat_map(|&b| if b == b'\n' { vec![b'\r', b'\n'] } else { vec![b] }).collect();
        assert_eq!(part1(&parse(&crlf)), 48384);
        assert_eq!(region_cost(&parse(b"#######\n#@.@.S#\n#S#####\n#######\n")[0]), 3);
    }
}
