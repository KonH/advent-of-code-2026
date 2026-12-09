//! Day 9 (optimized set). Same model as the baseline – every tile side is connected / not connected / unknown –
//! but with the data layout and rules of the C++ version (see ../README.md):
//! * one byte per tile holds both masks (connected sides in bits 0-3, blocked sides in bits 4-7); the degree rule is
//!   a 256-entry table;
//! * the local rules run as synchronous sweeps over the whole board (64 tiles per AVX-512 `vpermi2b` lookup), with a
//!   work-list fallback for boards that would need many sweeps;
//! * part 2 adds the path-end rule (two ends of one partial path must not be joined unless the path contains every
//!   tile); with it the propagation decides the whole loop on my input, the backtracking search is only a fallback.

#[cfg(all(target_feature = "avx512vbmi", target_feature = "avx512bw"))]
use std::arch::x86_64::*;

const OBST: u8 = 0x80;
const DAMAGED: u8 = 0x00;

/// Grid with a one-tile obstruction border, flat row-major (stride = width + 2).
/// `code`: OBST for '#' and the border, DAMAGED for '.', otherwise the port mask (bit 0 N, 1 E, 2 S, 3 W).
pub struct Input {
    height: usize,
    width: usize,
    stride: usize,
    code: Vec<u8>,
}

const fn code_table() -> [u8; 256] {
    let mut t = [DAMAGED; 256];
    t[b'#' as usize] = OBST;
    t[b'|' as usize] = 0b0101;
    t[b'-' as usize] = 0b1010;
    t[b'F' as usize] = 0b0110;
    t[b'7' as usize] = 0b1100;
    t[b'L' as usize] = 0b0011;
    t[b'J' as usize] = 0b1001;
    t
}
static CODE: [u8; 256] = code_table();

const fn cost_table() -> [i64; 16] {
    let mut c = [0i64; 16];
    c[0b0101] = 2;
    c[0b1010] = 3;
    c[0b0110] = 5;
    c[0b1100] = 7;
    c[0b0011] = 11;
    c[0b1001] = 13;
    c
}
static COST: [i64; 16] = cost_table();

const CONTRA: u16 = 0x8000;

/// Degree rule for state = yes | no << 4: CONTRA, or sides to connect (bits 0-3) | sides to block (bits 4-7).
const fn act_table() -> [u16; 256] {
    let mut a = [0u16; 256];
    let mut s = 0;
    while s < 256 {
        let y = (s & 15) as u32;
        let m = (s >> 4) as u32;
        let f = 15 & !(y | m);
        let py = y.count_ones();
        let pf = f.count_ones();
        a[s] = if s == 0xFF {
            0 // obstruction: "all sides connected and blocked", never acts
        } else if y & m != 0 || py > 2 || py + pf < 2 {
            CONTRA
        } else if py == 2 && f != 0 {
            (f << 4) as u16
        } else if py + pf == 2 && f != 0 {
            f as u16
        } else {
            0
        };
        s += 1;
    }
    a
}
static ACT: [u16; 256] = act_table();

const fn act8_table() -> [u8; 256] {
    let a = act_table();
    let mut t = [0u8; 256];
    let mut s = 0;
    while s < 256 {
        t[s] = if a[s] & CONTRA != 0 { 0 } else { a[s] as u8 };
        s += 1;
    }
    t
}
static ACT8: [u8; 256] = act8_table();

const fn bad_table() -> [u8; 256] {
    let a = act_table();
    let mut t = [0u8; 256];
    let mut s = 0;
    while s < 256 {
        t[s] = (a[s] & CONTRA != 0) as u8;
        s += 1;
    }
    t
}
static BAD: [u8; 256] = bad_table();

/// MIRROR[a][d]: what an action `a` writes on the neighbour in direction d (the opposite side).
const fn mirror_table() -> [[u8; 4]; 256] {
    let mut t = [[0u8; 4]; 256];
    let mut a = 0;
    while a < 256 {
        let mut d = 0;
        while d < 4 {
            let o = d ^ 2;
            let mut v = 0u8;
            if (a >> d) & 1 != 0 {
                v |= 1 << o;
            }
            if (a >> (d + 4)) & 1 != 0 {
                v |= 16 << o;
            }
            t[a][d] = v;
            d += 1;
        }
        a += 1;
    }
    t
}
static MIRROR: [[u8; 4]; 256] = mirror_table();

pub fn parse(data: &[u8]) -> Input {
    let len = data.len();
    let w = data.iter().position(|&b| b == b'\n').unwrap_or(len);
    let mut grid = w > 0 && (len % (w + 1) == 0 || len % (w + 1) == w) && !data.contains(&b'\r');
    let h = if grid { (len + 1) / (w + 1) } else { 0 };
    if grid {
        grid = (0..h.saturating_sub(1)).all(|r| data[r * (w + 1) + w] == b'\n');
    }
    if !grid {
        // General path: trimmed non-empty lines, short lines padded with obstructions.
        let rows: Vec<&[u8]> = data
            .split(|&b| b == b'\n')
            .map(|l| l.trim_ascii())
            .filter(|l| !l.is_empty())
            .collect();
        let width = rows.iter().map(|r| r.len()).max().unwrap_or(0);
        let stride = width + 2;
        let mut code = vec![OBST; stride * (rows.len() + 2)];
        for (r, row) in rows.iter().enumerate() {
            for (c, &ch) in row.iter().enumerate() {
                code[(r + 1) * stride + c + 1] = CODE[ch as usize];
            }
        }
        return Input { height: rows.len(), width, stride, code };
    }
    let stride = w + 2;
    let mut code = vec![OBST; stride * (h + 2)];
    for (r, src) in data.chunks(w + 1).take(h).enumerate() {
        let dst = &mut code[(r + 1) * stride + 1..(r + 1) * stride + 1 + w];
        for (d, &ch) in dst.iter_mut().zip(&src[..w]) {
            *d = CODE[ch as usize];
        }
    }
    Input { height: h, width: w, stride, code }
}

/// What a neighbour with code q contributes to the facing side of a damaged tile (branch-free selects).
#[inline(always)]
fn facing(q: u8, back: u32, yes: u8, no: u8) -> u8 {
    let piece = if q.wrapping_sub(1) < 15 { if (q >> back) & 1 != 0 { yes } else { no } } else { 0 };
    (if q == OBST { no } else { 0 }) | piece
}

/// Initial side masks: given pieces, obstructions and given neighbours; obstructions (and the border) get 0xFF.
fn initial_state(inp: &Input, st: &mut [u8]) {
    let s = inp.stride;
    let n = inp.code.len();
    let c = &inp.code[..];
    st[..s].fill(0xFF);
    st[n - s..].fill(0xFF);
    for i in s..n - s {
        let k = c[i];
        let nb = facing(c[i - s], 2, 0x01, 0x10)
            | facing(c[i + 1], 3, 0x02, 0x20)
            | facing(c[i + s], 0, 0x04, 0x40)
            | facing(c[i - 1], 1, 0x08, 0x80);
        let own = if k == OBST { 0xFF } else { k | ((!k & 15) << 4) };
        st[i] = if k == DAMAGED { nb } else { own };
    }
}

/// dst[k] = table[src[k]] (when dst is given); returns the OR of all looked-up bytes. With AVX-512 VBMI the table
/// is looked up 64 bytes at a time by two 128-byte permutes selected by the index's top bit.
fn lookup_or(table: &[u8; 256], src: &[u8], mut dst: Option<&mut [u8]>) -> u8 {
    let count = src.len();
    let mut k = 0;
    let mut acc = 0u8;
    #[cfg(all(target_feature = "avx512vbmi", target_feature = "avx512bw"))]
    // SAFETY: the target features are enabled at compile time; all loads/stores stay within src/dst (k + 64 <= count).
    unsafe {
        let t0 = _mm512_loadu_si512(table.as_ptr() as *const _);
        let t1 = _mm512_loadu_si512(table.as_ptr().add(64) as *const _);
        let t2 = _mm512_loadu_si512(table.as_ptr().add(128) as *const _);
        let t3 = _mm512_loadu_si512(table.as_ptr().add(192) as *const _);
        let mut any = _mm512_setzero_si512();
        while k + 64 <= count {
            let v = _mm512_loadu_si512(src.as_ptr().add(k) as *const _);
            let lo = _mm512_permutex2var_epi8(t0, v, t1);
            let hi = _mm512_permutex2var_epi8(t2, v, t3);
            let a = _mm512_mask_blend_epi8(_mm512_movepi8_mask(v), lo, hi);
            if let Some(d) = dst.as_deref_mut() {
                _mm512_storeu_si512(d.as_mut_ptr().add(k) as *mut _, a);
            }
            any = _mm512_or_si512(any, a);
            k += 64;
        }
        acc |= (_mm512_test_epi8_mask(any, any) != 0) as u8;
    }
    while k < count {
        let a = table[src[k] as usize];
        if let Some(d) = dst.as_deref_mut() {
            d[k] = a;
        }
        acc |= a;
        k += 1;
    }
    acc
}

const MAX_SWEEPS: usize = 48;

/// Local rules only, until nothing changes: synchronous sweeps (actions of all tiles, then each action ORed into its
/// tile and mirrored into the four neighbours), then a work-list for whatever is left after MAX_SWEEPS sweeps.
fn local_fixpoint(inp: &Input, st: &mut [u8], act: &mut [u8], stack: &mut [u32], queued: &mut [u8]) {
    let s = inp.stride;
    let n = inp.code.len();
    for _ in 0..MAX_SWEEPS {
        if lookup_or(&ACT8, &st[s..n - s], Some(&mut act[s..n - s])) == 0 {
            return;
        }
        for i in s..n - s {
            st[i] |= act[i]
                | ((act[i - 1] & 0x22) << 2)
                | ((act[i + 1] & 0x88) >> 2)
                | ((act[i - s] & 0x44) >> 2)
                | ((act[i + s] & 0x11) << 2);
        }
    }
    let off = [s.wrapping_neg(), 1, s, usize::MAX];
    let mut top = 0;
    for i in s..n - s {
        let c = (ACT8[st[i] as usize] != 0) as usize;
        stack[top] = i as u32;
        top += c;
        queued[i] = c as u8;
    }
    while top > 0 {
        top -= 1;
        let i = stack[top] as usize;
        queued[i] = 0;
        let a = ACT8[st[i] as usize];
        st[i] |= a;
        for d in 0..4 {
            let j = i.wrapping_add(off[d]);
            st[j] |= MIRROR[a as usize][d];
            let c = ((ACT8[st[j] as usize] != 0) & (queued[j] == 0) & (a != 0)) as usize;
            stack[top] = j as u32;
            top += c;
            queued[j] |= c as u8;
        }
    }
}

/// Σ cost × (1 + row + 1000 × column) over decided tiles; per row (1 + row) Σ cost + 1000 Σ cost × column.
fn board_cost(inp: &Input, st: &[u8]) -> i64 {
    let mut total = 0i64;
    for r in 0..inp.height {
        let row = &st[(r + 1) * inp.stride + 1..(r + 1) * inp.stride + 1 + inp.width];
        let (mut s1, mut s2) = (0i64, 0i64);
        for (c, &v) in row.iter().enumerate() {
            let cost = if (v | (v >> 4)) & 15 == 15 { COST[(v & 15) as usize] } else { 0 };
            s1 += cost;
            s2 += cost * c as i64;
        }
        total += (1 + r as i64) * s1 + 1000 * s2;
    }
    total
}

pub fn part1(inp: &Input) -> i64 {
    let n = inp.code.len();
    let mut st = vec![0u8; n];
    let mut act = vec![0u8; n];
    let mut stack = vec![0u32; n + 4];
    let mut queued = vec![0u8; n];
    initial_state(inp, &mut st);
    local_fixpoint(inp, &mut st, &mut act, &mut stack, &mut queued);
    board_cost(inp, &st)
}

/// Part 2 state: tile masks, path ends / lengths (only meaningful at path ends), work stack and undo trail.
struct Loop<'a> {
    inp: &'a Input,
    s: usize,
    n: usize,
    off: [usize; 4],
    st: Vec<u8>,
    end: Vec<u32>,
    len: Vec<u32>,
    stack: Vec<u32>,
    queued: Vec<u8>,
    top: usize,
    tiles: u32,
    record: bool,
    trail: Vec<(u32, u32)>, // (index, old value): index < n → st, < 2n → end, else len
    answer: i64,
}

impl<'a> Loop<'a> {
    fn new(inp: &'a Input) -> Self {
        let n = inp.code.len();
        let s = inp.stride;
        Loop {
            inp,
            s,
            n,
            off: [s.wrapping_neg(), 1, s, usize::MAX],
            st: vec![0; n],
            end: vec![0; n],
            len: vec![0; n],
            stack: vec![0; n + 4],
            queued: vec![0; n],
            top: 0,
            tiles: 0,
            record: false,
            trail: Vec::new(),
            answer: 0,
        }
    }

    fn solve(&mut self) -> i64 {
        let (s, n) = (self.s, self.n);
        initial_state(self.inp, &mut self.st);
        {
            let mut act = vec![0u8; n];
            local_fixpoint(self.inp, &mut self.st, &mut act, &mut self.stack, &mut self.queued);
        }
        if lookup_or(&BAD, &self.st, None) != 0 {
            return 0; // contradiction: not a valid board
        }
        let st = &self.st;
        self.tiles = st.iter().filter(|&&v| v != 0xFF).count() as u32;
        let connected = st.iter().filter(|&&v| v != 0xFF && v & 15 != 0).count() as u32;
        let ends: Vec<u32> =
            (s..n - s).filter(|&i| st[i] != 0xFF && (st[i] & 15).count_ones() == 1).map(|i| i as u32).collect();
        // Walk every path from one end to the other with eight walkers side by side (one hop is a dependency
        // chain); a walker at its far end stores partner end + length at both ends and takes the next unvisited end.
        let mut done = vec![false; n];
        let off5 = [self.off[0], self.off[1], self.off[2], self.off[3], 0];
        const W: usize = 8;
        let mut w_start = [0usize; W];
        let mut w_cur = [0usize; W];
        let mut w_in = [15u32; W];
        let mut w_len = [0u32; W];
        let mut k = 0;
        let mut active = 0;
        let start = |w: usize, k: &mut usize, done: &mut [bool], ws: &mut [usize; W], wc: &mut [usize; W],
                     wi: &mut [u32; W], wl: &mut [u32; W]|
         -> bool {
            while *k < ends.len() && done[ends[*k] as usize] {
                *k += 1;
            }
            if *k == ends.len() {
                ws[w] = 0;
                wc[w] = 0;
                wi[w] = 15; // parked on a border obstruction: every side counts as "came in"
                wl[w] = 0;
                return false;
            }
            let e = ends[*k] as usize;
            *k += 1;
            let d0 = (st[e] & 15).trailing_zeros() as usize;
            done[e] = true;
            ws[w] = e;
            wc[w] = e.wrapping_add(off5[d0]);
            wi[w] = 1 << (d0 ^ 2);
            wl[w] = 2;
            true
        };
        for w in 0..W {
            active += start(w, &mut k, &mut done, &mut w_start, &mut w_cur, &mut w_in, &mut w_len) as usize;
        }
        let (mut end, mut len) = (std::mem::take(&mut self.end), std::mem::take(&mut self.len));
        while active > 0 {
            for w in 0..W {
                let rest = (st[w_cur[w]] & 15) as u32 & !w_in[w];
                if rest != 0 {
                    w_cur[w] = w_cur[w].wrapping_add(off5[rest.trailing_zeros() as usize]);
                    w_in[w] = ((rest << 2) | (rest >> 2)) & 15;
                    w_len[w] += 1;
                } else if w_in[w] != 15 {
                    let (a, b) = (w_start[w], w_cur[w]);
                    done[b] = true;
                    end[a] = b as u32;
                    end[b] = a as u32;
                    len[a] = w_len[w];
                    len[b] = w_len[w];
                    if !start(w, &mut k, &mut done, &mut w_start, &mut w_cur, &mut w_in, &mut w_len) {
                        active -= 1;
                    }
                }
            }
        }
        let covered: u32 = ends.iter().map(|&e| if end[e as usize] > e { len[e as usize] } else { 0 }).sum();
        self.end = end;
        self.len = len;
        if covered != connected {
            return self.closed_loop(connected);
        }
        // Path-end rule for the paths found: two ends of one path that are neighbours must not be connected.
        for &e in &ends {
            let i = e as usize;
            let f = self.end[i] as usize;
            if f <= i || self.len[i] >= self.tiles {
                continue;
            }
            let d = if f - i == 1 { 1 } else if f - i == s { 2 } else { continue };
            let v = self.st[i];
            if (v | (v >> 4)) & (1 << d) == 0 && !self.set_side(i, d, false) {
                return 0;
            }
        }
        if !self.propagate() {
            return 0;
        }
        self.record = true;
        if self.search(s) { self.answer } else { 0 }
    }

    /// A closed loop among the known connections is only valid if it is the complete answer.
    fn closed_loop(&mut self, connected: u32) -> i64 {
        if connected != self.tiles || self.st.iter().any(|&v| v != 0xFF && (v & 15).count_ones() != 2) {
            return 0;
        }
        let startt = self.st.iter().position(|&v| v != 0xFF).unwrap();
        let (mut cur, mut came) = (startt, 0u32);
        let mut count = 0;
        loop {
            let rest = (self.st[cur] & 15) as u32 & !came;
            let d = rest.trailing_zeros() as usize;
            cur = cur.wrapping_add(self.off[d]);
            came = 1 << (d ^ 2);
            count += 1;
            if cur == startt {
                break;
            }
        }
        if count == self.tiles { board_cost(self.inp, &self.st) } else { 0 }
    }

    #[inline]
    fn set_st(&mut self, i: usize, v: u8) {
        if self.record {
            self.trail.push((i as u32, self.st[i] as u32));
        }
        self.st[i] = v;
    }
    #[inline]
    fn set_end(&mut self, i: usize, v: u32) {
        if self.record {
            self.trail.push(((self.n + i) as u32, self.end[i]));
        }
        self.end[i] = v;
    }
    #[inline]
    fn set_len(&mut self, i: usize, v: u32) {
        if self.record {
            self.trail.push(((2 * self.n + i) as u32, self.len[i]));
        }
        self.len[i] = v;
    }
    #[inline]
    fn push(&mut self, i: usize) {
        if self.queued[i] == 0 && ACT[self.st[i] as usize] != 0 {
            self.queued[i] = 1;
            self.stack[self.top] = i as u32;
            self.top += 1;
        }
    }
    fn clear_stack(&mut self) {
        while self.top > 0 {
            self.top -= 1;
            self.queued[self.stack[self.top] as usize] = 0;
        }
    }

    /// Path bookkeeping for a new connection a-b; a tile with one connection now was a path of its own.
    fn join(&mut self, a: usize, b: usize) -> bool {
        let solo_a = (self.st[a] & 15).count_ones() == 1;
        let solo_b = (self.st[b] & 15).count_ones() == 1;
        let ea = if solo_a { a } else { self.end[a] as usize };
        let eb = if solo_b { b } else { self.end[b] as usize };
        if ea == b {
            return self.len[a] == self.tiles; // closes a loop: only the loop through every tile
        }
        let l = (if solo_a { 1 } else { self.len[a] }) + (if solo_b { 1 } else { self.len[b] });
        self.set_end(ea, eb as u32);
        self.set_end(eb, ea as u32);
        self.set_len(ea, l);
        self.set_len(eb, l);
        if l < self.tiles {
            let diff = eb.wrapping_sub(ea);
            let d = if diff == 1 {
                1
            } else if diff == usize::MAX {
                3
            } else if diff == self.s {
                2
            } else if diff == self.s.wrapping_neg() {
                0
            } else {
                return true;
            };
            let v = self.st[ea];
            if (v | (v >> 4)) & (1 << d) == 0 {
                return self.set_side(ea, d, false);
            }
        }
        true
    }

    fn set_side(&mut self, i: usize, d: usize, connect: bool) -> bool {
        let j = i.wrapping_add(self.off[d]);
        let o = d ^ 2;
        let (vi, vj) = (self.st[i], self.st[j]);
        if connect {
            if vi & (16 << d) != 0 || vj & (16 << o) != 0 || (vi & 15).count_ones() >= 2 || (vj & 15).count_ones() >= 2
            {
                return false;
            }
            self.set_st(i, vi | (1 << d));
            self.set_st(j, vj | (1 << o));
            self.push(i);
            self.push(j);
            return self.join(i, j);
        }
        if vi & (1 << d) != 0 || vj & (1 << o) != 0 {
            return false;
        }
        self.set_st(i, vi | (16 << d));
        self.set_st(j, vj | (16 << o));
        self.push(i);
        self.push(j);
        true
    }

    fn propagate(&mut self) -> bool {
        while self.top > 0 {
            self.top -= 1;
            let i = self.stack[self.top] as usize;
            self.queued[i] = 0;
            let a = ACT[self.st[i] as usize];
            if a == 0 {
                continue;
            }
            if a & CONTRA != 0 {
                self.clear_stack();
                return false;
            }
            let mut bits = (a | (a >> 4)) as u32 & 15;
            while bits != 0 {
                let d = bits.trailing_zeros() as usize;
                bits &= bits - 1;
                let v = self.st[i];
                if (v | (v >> 4)) & (1 << d) != 0 {
                    continue; // decided meanwhile (by a join)
                }
                if !self.set_side(i, d, (a >> d) & 1 != 0) {
                    self.clear_stack();
                    return false;
                }
            }
        }
        true
    }

    fn undo(&mut self, mark: usize) {
        let n = self.n as u32;
        while self.trail.len() > mark {
            let (idx, old) = self.trail.pop().unwrap();
            if idx < n {
                self.st[idx as usize] = old as u8;
            } else if idx < 2 * n {
                self.end[(idx - n) as usize] = old;
            } else {
                self.len[(idx - 2 * n) as usize] = old;
            }
        }
    }

    /// Depth-first search over the sides left unknown (east / south, row-major from `from`).
    fn search(&mut self, from: usize) -> bool {
        let limit = self.n - self.s;
        let Some(i) = (from..limit).find(|&i| !(self.st[i] | (self.st[i] >> 4)) & 6 != 0) else {
            self.answer = board_cost(self.inp, &self.st);
            return true;
        };
        let d = if !(self.st[i] | (self.st[i] >> 4)) & 2 != 0 { 1 } else { 2 };
        let mark = self.trail.len();
        for connect in [true, false] {
            if self.set_side(i, d, connect) && self.propagate() && self.search(i) {
                return true;
            }
            self.clear_stack();
            self.undo(mark);
        }
        false
    }
}

pub fn part2(inp: &Input) -> i64 {
    Loop::new(inp).solve()
}

#[cfg(test)]
mod tests {
    use super::*;

    const EXAMPLES: [(&str, &[u8], i64, i64); 3] = [
        ("Example1", b"...#..\n......\nF...F.\nL..7..\n......\n...#..\n", 290521, 662985),
        ("Example2", b"F-7\n|#|\nL-J\n", 50104, 50104),
        (
            "Example3",
            b"..........\n.|.F..|...\n..|....-..\n...L.F-..J\nL...#...-.\n.....-...|\n..7#L..|..\n|.........\n..||..-.-.\n..........\n",
            1853455,
            2663193,
        ),
    ];

    #[test]
    fn examples() {
        for (name, text, p1, p2) in EXAMPLES {
            assert_eq!(part1(&parse(text)), p1, "{name} part 1");
            assert_eq!(part2(&parse(text)), p2, "{name} part 2");
        }
    }

    #[test]
    fn general_parse_path() {
        let crlf = b"..........\r\n.|.F..|...\r\n..|....-..\r\n...L.F-..J\r\nL...#...-.\r\n.....-...|\r\n..7#L..|..\r\n|.........\r\n..||..-.-.\r\n..........";
        assert_eq!(part2(&parse(crlf)), 2663193);
        assert_eq!(part1(&parse(b"F-7\n|#|\nL-J")), 50104);
    }
}
