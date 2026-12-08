//! Day 6 (optimized set) - same design as the C++ variant:
//!  * parse: AVX-512 separator bitmask -> every number converted from the 8 bytes before its separator (SWAR),
//!    wires appended branch-free to two u16 edge arrays; then fixed 4-slot adjacency rows (`deg[a]++`) without a
//!    duplicate test. A complete n x n grid has exactly 2n(n-1) distinct wires, so a matching wire count (and no
//!    degree > 4) proves there were no duplicates; otherwise a slow path rebuilds with a duplicate test.
//!  * part 1: no BFS - walk the main diagonal from a corner using local structure only (n/2 steps).
//!  * part 2: no BFS - rebuild the grid row by row (row 0 = border walk, then "the neighbour of the cell above
//!    that is not its left/right/upper neighbour") until anchors 1, 2, 3 and the target are placed; then try the
//!    8 symmetries.

pub const NONE: u16 = 0xFFFF;

pub struct Graph {
    pub adj: Vec<u16>, // adj[4*id..4*id+4], unused = NONE
    pub deg: Vec<u16>,
    pub lights: usize,
}

pub type Input = Graph;

#[derive(Clone, Copy)]
pub struct Anchor {
    pub id: usize,
    pub x: i64,
    pub y: i64,
}

pub const ANCHORS: [Anchor; 3] = [Anchor { id: 1, x: 47, y: 30 }, Anchor { id: 2, x: 29, y: 59 }, Anchor { id: 3, x: 56, y: 35 }];
pub const TARGET: usize = 2026;

#[inline(always)]
fn row64(adj: &[u16], id: usize) -> u64 {
    let r = &adj[4 * id..4 * id + 4];
    r[0] as u64 | (r[1] as u64) << 16 | (r[2] as u64) << 32 | (r[3] as u64) << 48
}

#[inline(always)]
fn row_has(row: u64, v: u32) -> bool {
    let x = row ^ (0x0001_0001_0001_0001u64.wrapping_mul(v as u64));
    (x.wrapping_sub(0x0001_0001_0001_0001) & !x & 0x8000_8000_8000_8000) != 0
}

#[inline(always)]
fn separators(p: &[u8]) -> u64 {
    #[cfg(target_feature = "avx512bw")]
    unsafe {
        use std::arch::x86_64::*;
        let v = _mm512_sub_epi8(_mm512_loadu_si512(p.as_ptr() as *const _), _mm512_set1_epi8(b'0' as i8));
        _mm512_cmpgt_epu8_mask(v, _mm512_set1_epi8(9))
    }
    #[cfg(not(target_feature = "avx512bw"))]
    {
        let mut m = 0u64;
        for (i, &c) in p[..64].iter().enumerate() {
            m |= ((c.wrapping_sub(b'0') > 9) as u64) << i;
        }
        m
    }
}

/// The number whose `len` (1..8) digits end right before byte 8 of `w`.
#[inline(always)]
fn number(w: u64, len: usize) -> u32 {
    let mut x = (w & 0x0F0F_0F0F_0F0F_0F0F) & (!0u64 << (64 - 8 * len));
    x = x.wrapping_mul(10).wrapping_add(x >> 8);
    x = ((x & 0x00FF_00FF_00FF_00FF).wrapping_mul(1 + (100 << 16))) >> 16;
    x = ((x & 0x0000_FFFF_0000_FFFF).wrapping_mul(1 + (10000 << 32))) >> 32;
    x as u32
}

fn isqrt(v: usize) -> usize {
    let mut n = 0;
    while (n + 1) * (n + 1) <= v {
        n += 1;
    }
    n
}

pub fn parse(data: &[u8]) -> Input {
    let n = data.len();
    let mut ea: Vec<u16> = Vec::with_capacity(n / 2 + 2);
    let mut eb: Vec<u16> = Vec::with_capacity(n / 2 + 2);
    let (pa, pb) = (ea.as_mut_ptr(), eb.as_mut_ptr());
    let mut edges = 0usize;
    let (mut head, mut max_id) = (0u32, 0u32);
    let mut prev = usize::MAX; // previous separator
    let mut emit = |sep: usize, prev: &mut usize| {
        let len = sep.wrapping_sub(*prev) - 1;
        *prev = sep;
        if len == 0 {
            return;
        }
        assert!(len <= 5, "light id too large");
        let w = if sep >= 8 {
            // SAFETY: sep <= n, so bytes sep-8..sep are inside data
            unsafe { (data.as_ptr().add(sep - 8) as *const u64).read_unaligned() }
        } else {
            let mut b = [0u8; 8];
            b[8 - sep..].copy_from_slice(&data[..sep]);
            u64::from_le_bytes(b)
        };
        let v = number(w, len);
        let is_head = sep < n && unsafe { *data.get_unchecked(sep) } == b'-';
        max_id = max_id.max(v);
        // SAFETY: at most one wire per number, and a number takes at least 2 bytes (digit + separator)
        unsafe {
            *pa.add(edges) = head as u16;
            *pb.add(edges) = v as u16;
        }
        edges += (!is_head) as usize;
        head = if is_head { v } else { head };
    };
    let mut blk = 0;
    while blk + 64 <= n {
        let mut m = separators(&data[blk..blk + 64]);
        while m != 0 {
            emit(blk + m.trailing_zeros() as usize, &mut prev);
            m &= m - 1;
        }
        blk += 64;
    }
    if blk < n {
        let mut buf = [b'\n'; 64];
        buf[..n - blk].copy_from_slice(&data[blk..]);
        let mut m = separators(&buf) & ((1u64 << (n - blk)) - 1);
        while m != 0 {
            emit(blk + m.trailing_zeros() as usize, &mut prev);
            m &= m - 1;
        }
    }
    if prev.wrapping_add(1) < n {
        emit(n, &mut prev);
    }
    assert!(max_id < NONE as u32, "light id too large");
    // SAFETY: the first `edges` entries were written above
    unsafe {
        ea.set_len(edges);
        eb.set_len(edges);
    }

    let cap = max_id as usize + 1;
    let mut adj = vec![NONE; cap * 4];
    let mut deg = vec![0u16; cap];
    let mut over = 0u16;
    // SAFETY: every id is <= max_id < cap, so all indices are in bounds
    unsafe {
        let (ad, dg) = (adj.as_mut_ptr(), deg.as_mut_ptr());
        for i in 0..edges {
            let (a, b) = (*pa.add(i) as usize, *pb.add(i) as usize);
            let da = *dg.add(a);
            *ad.add(4 * a + (da & 3) as usize) = b as u16;
            *dg.add(a) = da + 1;
            let db = *dg.add(b);
            *ad.add(4 * b + (db & 3) as usize) = a as u16;
            *dg.add(b) = db + 1;
            over |= da | db;
        }
    }
    let lights = deg.iter().filter(|&&d| d != 0).count();
    let side = isqrt(lights);
    if !(side * side == lights && over >> 2 == 0 && edges == 2 * side * (side.max(1) - 1)) {
        // slow path: duplicate wires (or not a grid at all)
        adj.fill(NONE);
        deg.fill(0);
        for i in 0..edges {
            let (a, b) = (ea[i] as usize, eb[i] as usize);
            if a == b || row_has(row64(&adj, a), b as u32) {
                continue;
            }
            assert!(deg[a] < 4 && deg[b] < 4, "not a grid: more than 4 wires");
            adj[4 * a + deg[a] as usize] = b as u16;
            deg[a] += 1;
            adj[4 * b + deg[b] as usize] = a as u16;
            deg[b] += 1;
        }
    }
    Graph { adj, deg, lights }
}

fn find_corner(g: &Graph) -> usize {
    g.deg.iter().position(|&d| d == 2).expect("no corner")
}

/// The common neighbour of a and b other than `except`.
fn common_except(g: &Graph, a: usize, b: usize, except: usize) -> usize {
    let rb = row64(&g.adj, b);
    for k in 0..g.deg[a] as usize {
        let w = g.adj[4 * a + k] as usize;
        if w != except && row_has(rb, w as u32) {
            return w;
        }
    }
    panic!("not a grid")
}

pub fn part1(g: &Input) -> i64 {
    let n = isqrt(g.lights);
    assert!(n * n == g.lights && n % 2 == 1, "expected an odd square");
    if n == 1 {
        return g.deg.iter().position(|&d| d != 0).unwrap_or(0) as i64;
    }
    let mut p = find_corner(g);
    let mut q = common_except(g, g.adj[4 * p] as usize, g.adj[4 * p + 1] as usize, p);
    for _ in 1..n / 2 {
        let rp = row64(&g.adj, p);
        let mut fresh = [0usize; 2];
        let mut k = 0;
        for i in 0..4 {
            let w = g.adj[4 * q + i];
            // q's neighbours not adjacent to p (p itself is not in its own row)
            if w != NONE && !row_has(row64(&g.adj, w as usize), p as u32) && k < 2 {
                fresh[k] = w as usize;
                k += 1;
            }
        }
        let _ = rp;
        let next = common_except(g, fresh[0], fresh[1], q);
        p = q;
        q = next;
    }
    q as i64
}

pub fn place(g: &Graph, anchors: &[Anchor], id: usize) -> (i64, i64) {
    let n = isqrt(g.lights);
    let cap = g.deg.len();
    let mut want: Vec<usize> = anchors.iter().map(|a| a.id).collect();
    want.push(id);
    assert!(want.iter().all(|&w| w < cap && g.deg[w] != 0), "unknown light");
    let mut row_of = vec![-1i16; cap];
    let mut col_of = vec![-1i16; cap];
    let mut prev = vec![0u16; n];
    let mut cur = vec![0u16; n];
    cur[0] = find_corner(g) as u16;
    if n > 1 {
        cur[1] = g.adj[4 * cur[0] as usize];
        for c in 2..n {
            let x = cur[c - 1] as usize;
            let mut next = NONE;
            for k in 0..4 {
                let w = g.adj[4 * x + k];
                if w != NONE && w != cur[c - 2] && g.deg[w as usize] < 4 {
                    next = w;
                }
            }
            cur[c] = next;
        }
    }
    for c in 0..n {
        row_of[cur[c] as usize] = 0;
        col_of[cur[c] as usize] = c as i16;
    }
    let mut r = 1;
    while r < n && !want.iter().all(|&w| row_of[w] >= 0) {
        std::mem::swap(&mut prev, &mut cur); // cur now holds row r-2
        for c in 0..n {
            let u = prev[c] as usize;
            let left = if c > 0 { prev[c - 1] } else { NONE };
            let right = if c + 1 < n { prev[c + 1] } else { NONE };
            let up = if r > 1 { cur[c] } else { NONE };
            let mut down = NONE;
            for k in 0..4 {
                let w = g.adj[4 * u + k];
                if w != NONE && w != left && w != right && w != up {
                    down = w;
                }
            }
            cur[c] = down;
        }
        for c in 0..n {
            row_of[cur[c] as usize] = r as i16;
            col_of[cur[c] as usize] = c as i16;
        }
        r += 1;
    }
    let o = anchors[0];
    let offset = |swap: bool, sx: i64, sy: i64, light: usize| {
        let dr = (row_of[light] - row_of[o.id]) as i64;
        let dc = (col_of[light] - col_of[o.id]) as i64;
        if swap { (sx * dc, sy * dr) } else { (sx * dr, sy * dc) }
    };
    for swap in [false, true] {
        for sx in [1i64, -1] {
            for sy in [1i64, -1] {
                let u = offset(swap, sx, sy, anchors[1].id);
                let d = (anchors[1].x - o.x, anchors[1].y - o.y);
                let spacing = if u.0 != 0 { d.0 / u.0 } else if u.1 != 0 { d.1 / u.1 } else { 0 };
                if spacing <= 0 {
                    continue;
                }
                let fits = anchors.iter().all(|a| {
                    let q = offset(swap, sx, sy, a.id);
                    o.x + spacing * q.0 == a.x && o.y + spacing * q.1 == a.y
                });
                if fits {
                    let t = offset(swap, sx, sy, id);
                    return (o.x + spacing * t.0, o.y + spacing * t.1);
                }
            }
        }
    }
    panic!("no orientation matches the anchors")
}

pub fn part2(g: &Input) -> String {
    let (x, y) = place(g, &ANCHORS, TARGET);
    format!("{x},{y}")
}

#[cfg(test)]
mod tests {
    use super::*;

    const EXAMPLE: &[u8] = b"7-8\n6-9,8\n1-4,6\n5-7,6,2\n9-2,4\n3-1\n8-3\n";

    #[test]
    fn examples() {
        let g = parse(EXAMPLE);
        assert_eq!(g.lights, 9);
        assert_eq!(part1(&g), 6);
        let a = [Anchor { id: 1, x: 11, y: 20 }, Anchor { id: 2, x: 10, y: 22 }, Anchor { id: 3, x: 12, y: 20 }];
        assert_eq!(place(&g, &a, 7), (12, 22));
        let s = [Anchor { id: 1, x: 22, y: 40 }, Anchor { id: 2, x: 20, y: 44 }, Anchor { id: 3, x: 24, y: 40 }];
        assert_eq!(place(&g, &s, 7), (24, 44));
        assert_eq!(parse(b"1-2\n2-1\n3-1,4\n4-2\n").lights, 4);
    }

    #[test]
    fn random_grids() {
        let mut seed = 0x2545F4914F6CDD1Du64;
        let mut rng = move || {
            seed ^= seed << 13;
            seed ^= seed >> 7;
            seed ^= seed << 17;
            seed
        };
        for _ in 0..200 {
            let n = 3 + 2 * (rng() % 12) as usize;
            let mut ids: Vec<usize> = (1..=3000).collect();
            for i in (1..ids.len()).rev() {
                ids.swap(i, rng() as usize % (i + 1));
            }
            let at = |r: usize, c: usize| ids[r * n + c];
            let mut wires = vec![Vec::new(); n * n];
            let mut wire = |i: usize, j: usize, rng: &mut dyn FnMut() -> u64| {
                let (i, j) = if rng() & 1 == 1 { (j, i) } else { (i, j) };
                wires[i].push(j);
                if rng() % 10 == 0 {
                    wires[j].push(i);
                }
            };
            for r in 0..n {
                for c in 0..n {
                    if c + 1 < n {
                        wire(r * n + c, r * n + c + 1, &mut rng);
                    }
                    if r + 1 < n {
                        wire(r * n + c, (r + 1) * n + c, &mut rng);
                    }
                }
            }
            let mut order: Vec<usize> = (0..n * n).collect();
            for i in (1..order.len()).rev() {
                order.swap(i, rng() as usize % (i + 1));
            }
            let mut text = String::new();
            for &i in &order {
                if wires[i].is_empty() {
                    continue;
                }
                let list: Vec<String> = wires[i].iter().map(|&k| ids[k].to_string()).collect();
                text += &format!("{}-{}\n", ids[i], list.join(","));
            }
            let g = parse(text.as_bytes());
            assert_eq!(g.lights, n * n);
            assert_eq!(part1(&g), at(n / 2, n / 2) as i64);
            let (sw, sx, sy, sp) = (rng() & 1 == 1, if rng() & 1 == 1 { 1 } else { -1 }, if rng() & 1 == 1 { 1 } else { -1 }, 1 + (rng() % 5) as i64);
            let plane = |r: usize, c: usize| {
                let (a, b) = if sw { (c as i64, r as i64) } else { (r as i64, c as i64) };
                (100 + sp * sx * a, 200 + sp * sy * b)
            };
            let cells: Vec<(usize, usize)> = (0..4).map(|_| (rng() as usize % n, rng() as usize % n)).collect();
            let [(r0, c0), (r1, c1), (r2, c2), (rt, ct)] = [cells[0], cells[1], cells[2], cells[3]];
            let (r0, c0, r1, c1, r2, c2) = (r0 as i64, c0 as i64, r1 as i64, c1 as i64, r2 as i64, c2 as i64);
            if (r0 == r1 && c0 == c1) || (r0 - r1) * (c0 - c2) == (r0 - r2) * (c0 - c1) {
                continue;
            }
            let mk = |r: i64, c: i64| {
                let p = plane(r as usize, c as usize);
                Anchor { id: at(r as usize, c as usize), x: p.0, y: p.1 }
            };
            let an = [mk(r0, c0), mk(r1, c1), mk(r2, c2)];
            assert_eq!(place(&g, &an, at(rt, ct)), plane(rt, ct));
        }
    }
}
