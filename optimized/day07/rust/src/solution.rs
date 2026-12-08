//! Day 7 (optimized set) - same design as the C++ variant:
//!  * parse: padded copy of the text read 8 bytes at a time: a name of <= 8 capital letters (SWAR letter test)
//!    *is* its 64-bit key (longer names, up to 13 letters, are packed base-27 with the top bit set); SWAR
//!    numbers; open-addressing hash table; rules in flat arrays.
//!  * part 1: forward worklist (Kahn's algorithm with "any one rule is enough") with a CSR waiting list.
//!  * part 2: weighted union-find with potentials collapses "at"/offset rules into components (the origin is an
//!    extra node with value 0); each "between" rule is one equation over component values; sparse elimination
//!    with Markowitz pivoting (bucket queue), fraction-free updates modulo 2^61-1, pivot rows dropped after use;
//!    X's variable is never a pivot, so X is determined iff a row {X: c} remains; value = rhs / c as a symmetric
//!    residue.

#[derive(Clone, Copy, PartialEq, Eq, Debug)]
pub enum Kind {
    At,
    Offset,
    Between,
}

pub struct Input {
    keys: Vec<u64>,
    slots: Vec<i32>,
    pub names: usize,
    pub kind: Vec<Kind>,
    pub target: Vec<i32>,
    pub a: Vec<i32>,
    pub b: Vec<i32>,
    pub x: Vec<i32>,
    pub y: Vec<i32>,
}

const GOLDEN: u64 = 0x9E37_79B9_7F4A_7C15;

fn pack(s: &[u8]) -> u64 {
    s.iter().fold(0u64, |k, &c| k * 27 + (c - b'A' + 1) as u64)
}

fn key_of(name: &[u8]) -> u64 {
    if name.len() <= 8 {
        let mut b = [0u8; 8];
        b[..name.len()].copy_from_slice(name);
        u64::from_le_bytes(b)
    } else {
        pack(name) | 1 << 63
    }
}

impl Input {
    pub fn find(&self, name: &str) -> Option<usize> {
        let key = key_of(name.as_bytes());
        let shift = 64 - self.keys.len().trailing_zeros();
        let mask = self.keys.len() - 1;
        let mut h = (key.wrapping_mul(GOLDEN) >> shift) as usize;
        while self.keys[h] != 0 {
            if self.keys[h] == key {
                return Some(self.slots[h] as usize);
            }
            h = (h + 1) & mask;
        }
        None
    }

    fn id(&mut self, key: u64, shift: &mut u32) -> i32 {
        let mask = self.keys.len() - 1;
        let mut h = (key.wrapping_mul(GOLDEN) >> *shift) as usize;
        loop {
            let k = unsafe { *self.keys.get_unchecked(h) };
            if k == key {
                return self.slots[h];
            }
            if k == 0 {
                break;
            }
            h = (h + 1) & mask;
        }
        self.keys[h] = key;
        self.slots[h] = self.names as i32;
        self.names += 1;
        if self.names * 2 > self.keys.len() {
            let old_k = std::mem::take(&mut self.keys);
            let old_s = std::mem::take(&mut self.slots);
            self.keys = vec![0; old_k.len() * 2];
            self.slots = vec![-1; old_k.len() * 2];
            *shift -= 1;
            let mask = self.keys.len() - 1;
            for (i, &k) in old_k.iter().enumerate() {
                if k != 0 {
                    let mut h = (k.wrapping_mul(GOLDEN) >> *shift) as usize;
                    while self.keys[h] != 0 {
                        h = (h + 1) & mask;
                    }
                    self.keys[h] = k;
                    self.slots[h] = old_s[i];
                }
            }
        }
        self.names as i32 - 1
    }
}

#[inline(always)]
fn load8(p: &[u8], i: usize) -> u64 {
    u64::from_le_bytes(p[i..i + 8].try_into().unwrap())
}

pub fn parse(text: &[u8]) -> Input {
    let lines = text.iter().filter(|&&c| c == b'\n').count() + 1;
    let mut inp = Input {
        keys: vec![0; 2048],
        slots: vec![-1; 2048],
        names: 0,
        kind: Vec::with_capacity(lines),
        target: Vec::with_capacity(lines),
        a: Vec::with_capacity(lines),
        b: Vec::with_capacity(lines),
        x: Vec::with_capacity(lines),
        y: Vec::with_capacity(lines),
    };
    let mut shift = 64 - 11;
    let mut buf = Vec::with_capacity(text.len() + 16);
    buf.extend_from_slice(text);
    buf.extend_from_slice(&[b'\n'; 16]);
    let end = text.len();
    let mut p = 0usize;
    macro_rules! name {
        () => {{
            let w = load8(&buf, p);
            let x = w.wrapping_sub(0x4141_4141_4141_4141);
            let m = (x | x.wrapping_add(0x6666_6666_6666_6666)) & 0x8080_8080_8080_8080;
            let len = if m != 0 { (m.trailing_zeros() >> 3) as usize } else { 8 };
            assert!(len > 0, "bad name");
            if len < 8 || buf[p + 8].wrapping_sub(b'A') >= 26 {
                p += len;
                inp.id(w & (!0u64 >> (64 - 8 * len)), &mut shift)
            } else {
                let s = p;
                while buf[p].wrapping_sub(b'A') < 26 {
                    p += 1;
                }
                assert!(p - s <= 13, "name too long");
                inp.id(pack(&buf[s..p]) | 1 << 63, &mut shift)
            }
        }};
    }
    macro_rules! integer {
        () => {{
            let neg = buf[p] == b'-';
            p += (buf[p] == b'-' || buf[p] == b'+') as usize;
            let mut x = load8(&buf, p).wrapping_sub(0x3030_3030_3030_3030);
            let bad = (x | x.wrapping_add(0x7676_7676_7676_7676)) & 0x8080_8080_8080_8080;
            let len = (bad.trailing_zeros() >> 3) as usize;
            assert!(len > 0 && len < 8, "bad number");
            x <<= 64 - 8 * len;
            x = x.wrapping_mul(10).wrapping_add(x >> 8);
            x = ((x & 0x00FF_00FF_00FF_00FF).wrapping_mul(1 + (100 << 16))) >> 16;
            x = ((x & 0x0000_FFFF_0000_FFFF).wrapping_mul(1 + (10000 << 32))) >> 32;
            p += len;
            if neg { -(x as i32) } else { x as i32 }
        }};
    }
    macro_rules! expect {
        ($lit:expr) => {{
            let lit: &[u8] = $lit;
            assert!(&buf[p..p + lit.len()] == lit, "syntax");
            p += lit.len();
        }};
    }
    while p < end {
        let c = buf[p];
        if c == b'\n' || c == b'\r' || c == b' ' {
            p += 1;
            continue;
        }
        let t = name!();
        expect!(b" is ");
        inp.target.push(t);
        if buf[p] == b'b' {
            expect!(b"between ");
            let a = name!();
            expect!(b" and ");
            let b = name!();
            inp.a.push(a);
            inp.b.push(b);
            inp.kind.push(Kind::Between);
            inp.x.push(0);
            inp.y.push(0);
        } else if buf[p] == b'a' {
            expect!(b"at ");
            let x = integer!();
            expect!(b",");
            let y = integer!();
            inp.x.push(x);
            inp.y.push(y);
            inp.kind.push(Kind::At);
            inp.a.push(-1);
            inp.b.push(-1);
        } else {
            let x = integer!();
            expect!(b",");
            let y = integer!();
            expect!(b" from ");
            let a = name!();
            inp.x.push(x);
            inp.y.push(y);
            inp.a.push(a);
            inp.kind.push(Kind::Offset);
            inp.b.push(-1);
        }
    }
    inp
}

pub fn resolve(inp: &Input) -> Vec<Option<(i64, i64)>> {
    let n = inp.names;
    let rules = inp.kind.len();
    let mut start = vec![0i32; n + 2];
    let mut pending = vec![0i32; rules];
    let mut queue: Vec<usize> = Vec::with_capacity(rules);
    let inputs = |r: usize, f: &mut dyn FnMut(usize)| match inp.kind[r] {
        Kind::At => {}
        Kind::Offset => f(inp.a[r] as usize),
        Kind::Between => {
            f(inp.a[r] as usize);
            if inp.b[r] != inp.a[r] {
                f(inp.b[r] as usize);
            }
        }
    };
    for r in 0..rules {
        let mut c = 0;
        inputs(r, &mut |v| {
            start[v + 2] += 1;
            c += 1;
        });
        pending[r] = c;
        if c == 0 {
            queue.push(r);
        }
    }
    for v in 0..n {
        start[v + 2] += start[v + 1];
    }
    let mut waiting = vec![0i32; start[n + 1] as usize];
    for r in 0..rules {
        inputs(r, &mut |v| {
            waiting[start[v + 1] as usize] = r as i32;
            start[v + 1] += 1;
        });
    }
    let mut pos: Vec<Option<(i64, i64)>> = vec![None; n];
    let mut qi = 0;
    while qi < queue.len() {
        let r = queue[qi];
        qi += 1;
        let t = inp.target[r] as usize;
        if pos[t].is_some() {
            continue;
        }
        pos[t] = Some(match inp.kind[r] {
            Kind::At => (inp.x[r] as i64, inp.y[r] as i64),
            Kind::Offset => {
                let (ax, ay) = pos[inp.a[r] as usize].unwrap();
                (ax + inp.x[r] as i64, ay + inp.y[r] as i64)
            }
            Kind::Between => {
                let (ax, ay) = pos[inp.a[r] as usize].unwrap();
                let (bx, by) = pos[inp.b[r] as usize].unwrap();
                ((ax + bx) / 2, (ay + by) / 2)
            }
        });
        for i in start[t] as usize..start[t + 1] as usize {
            let w = waiting[i] as usize;
            pending[w] -= 1;
            if pending[w] == 0 {
                queue.push(w);
            }
        }
    }
    pos
}

pub fn part1(inp: &Input) -> String {
    let id = inp.find("SHOVEL").expect("no SHOVEL");
    let (x, y) = resolve(inp)[id].expect("SHOVEL cannot be placed");
    format!("{x},{y}")
}

const P: u64 = (1 << 61) - 1;

#[inline(always)]
fn mulmod(a: u64, b: u64) -> u64 {
    let x = a as u128 * b as u128;
    let r = (x as u64 & P) + (x >> 61) as u64;
    if r >= P { r - P } else { r }
}
#[inline(always)]
fn submod(a: u64, b: u64) -> u64 {
    if a >= b { a - b } else { a + P - b }
}
fn modp(v: i64) -> u64 {
    v.rem_euclid(P as i64) as u64
}
fn powmod(mut a: u64, mut e: u64) -> u64 {
    let mut r = 1;
    while e > 0 {
        if e & 1 == 1 {
            r = mulmod(r, a);
        }
        a = mulmod(a, a);
        e >>= 1;
    }
    r
}
/// The integer whose residue is v; an exact non-integer value would show up as a huge residue.
fn symmetric(v: u64) -> i64 {
    let s = if v > P / 2 { -((P - v) as i64) } else { v as i64 };
    assert!(s.unsigned_abs() < 1 << 52, "position is not an integer");
    s
}

/// Row ids of one variable: inline storage with a heap fallback.
#[derive(Default, Clone)]
struct Occ {
    inl: [i32; 6],
    heap: Vec<i32>,
    size: usize,
}

impl Occ {
    #[inline(always)]
    fn as_slice(&self) -> &[i32] {
        if self.heap.is_empty() { &self.inl[..self.size] } else { &self.heap[..] }
    }
    #[inline(always)]
    fn push(&mut self, r: i32) {
        if self.heap.is_empty() && self.size < 6 {
            self.inl[self.size] = r;
        } else {
            if self.heap.is_empty() {
                self.heap.extend_from_slice(&self.inl[..self.size]);
            }
            self.heap.push(r);
        }
        self.size += 1;
    }
    #[inline(always)]
    fn remove(&mut self, r: i32) {
        let size = self.size;
        let d: &mut [i32] = if self.heap.is_empty() { &mut self.inl[..size] } else { &mut self.heap[..] };
        if let Some(i) = d.iter().position(|&x| x == r) {
            d[i] = d[size - 1];
            self.size -= 1;
            if !self.heap.is_empty() {
                self.heap.pop();
            }
        }
    }
}

pub fn solve(inp: &Input, id: usize) -> Option<(i64, i64)> {
    let n = inp.names;
    let origin = n;
    let rules = inp.kind.len();
    let mut parent: Vec<u32> = (0..=n as u32).collect();
    let mut px = vec![0i64; n + 1];
    let mut py = vec![0i64; n + 1];
    let mut path: Vec<u32> = Vec::with_capacity(64);
    let mut find = |v0: usize, parent: &mut Vec<u32>, px: &mut Vec<i64>, py: &mut Vec<i64>| -> usize {
        let mut v = v0;
        path.clear();
        while parent[v] as usize != v {
            path.push(v as u32);
            v = parent[v] as usize;
        }
        for &u in path.iter().rev() {
            let u = u as usize;
            let pu = parent[u] as usize;
            if pu != v {
                px[u] += px[pu];
                py[u] += py[pu];
            }
            parent[u] = v as u32;
        }
        v
    };
    for r in 0..rules {
        if inp.kind[r] == Kind::Between {
            continue;
        }
        let t = inp.target[r] as usize;
        let a = if inp.kind[r] == Kind::At { origin } else { inp.a[r] as usize };
        let rt = find(t, &mut parent, &mut px, &mut py);
        let ra = find(a, &mut parent, &mut px, &mut py);
        if rt == ra {
            continue;
        }
        parent[rt] = ra as u32;
        px[rt] = px[a] + inp.x[r] as i64 - px[t];
        py[rt] = py[a] + inp.y[r] as i64 - py[t];
    }
    let ro = find(origin, &mut parent, &mut px, &mut py);
    let (vox, voy) = (-px[origin], -py[origin]);
    let rx = find(id, &mut parent, &mut px, &mut py);
    if rx == ro {
        return Some((vox + px[id], voy + py[id]));
    }

    const CAP: usize = 24;
    let betweens = inp.kind.iter().filter(|&&k| k == Kind::Between).count();
    let mut var_of = vec![-1i32; n + 1];
    let mut vars = 0usize;
    // row slices are written before they are read (len[] says how much is valid): skip zero-filling ~100 KB
    let mut tv: Vec<i32> = Vec::with_capacity(betweens * CAP);
    let mut tc: Vec<u64> = Vec::with_capacity(betweens * CAP);
    // SAFETY: plain integers, every slot is written before it is read (reads are bounded by len[row])
    unsafe {
        tv.set_len(betweens * CAP);
        tc.set_len(betweens * CAP);
    }
    let mut len = vec![0u8; betweens];
    let mut rhs_x = vec![0u64; betweens];
    let mut rhs_y = vec![0u64; betweens];
    let mut rows = 0usize;
    for r in 0..rules {
        if inp.kind[r] != Kind::Between {
            continue;
        }
        let nodes = [inp.target[r] as usize, inp.a[r] as usize, inp.b[r] as usize];
        const COEFS: [i64; 3] = [2, -1, -1];
        let (mut rv, mut c, mut cnt) = ([0usize; 3], [0i64; 3], 0usize);
        let (mut bx, mut by) = (0i64, 0i64);
        for k in 0..3 {
            let v = nodes[k];
            let root = find(v, &mut parent, &mut px, &mut py);
            bx -= COEFS[k] * px[v];
            by -= COEFS[k] * py[v];
            if root == ro {
                bx -= COEFS[k] * vox;
                by -= COEFS[k] * voy;
                continue;
            }
            if var_of[root] < 0 {
                var_of[root] = vars as i32;
                vars += 1;
            }
            let var = var_of[root] as usize;
            let mut j = 0;
            while j < cnt && rv[j] != var {
                j += 1;
            }
            if j == cnt {
                rv[cnt] = var;
                c[cnt] = 0;
                cnt += 1;
            }
            c[j] += COEFS[k];
        }
        let base = rows * CAP;
        let mut l = 0;
        for j in 0..cnt {
            if c[j] != 0 {
                tv[base + l] = rv[j] as i32;
                tc[base + l] = modp(c[j]);
                l += 1;
            }
        }
        len[rows] = l as u8;
        rhs_x[rows] = modp(bx);
        rhs_y[rows] = modp(by);
        rows += 1;
    }
    if var_of[rx] < 0 {
        return None;
    }
    let xv = var_of[rx] as usize;

    let mut occ: Vec<Occ> = vec![Occ::default(); vars];
    for r in 0..rows {
        for j in 0..len[r] as usize {
            occ[tv[r * CAP + j] as usize].push(r as i32);
        }
    }
    let max_count = rows + 1;
    let mut head = vec![-1i32; max_count + 1];
    let mut next = vec![-1i32; vars];
    let mut prev = vec![-1i32; vars];
    let mut bucket_of = vec![-1i32; vars];
    let mut dead = vec![false; vars];
    let mut min_bucket = max_count;
    macro_rules! unlink {
        ($v:expr) => {{
            let v = $v;
            let b = bucket_of[v];
            if b >= 0 {
                if prev[v] >= 0 { next[prev[v] as usize] = next[v]; } else { head[b as usize] = next[v]; }
                if next[v] >= 0 { prev[next[v] as usize] = prev[v]; }
                bucket_of[v] = -1;
            }
        }};
    }
    macro_rules! link {
        ($v:expr) => {{
            let v = $v;
            let b = occ[v].size;
            prev[v] = -1;
            next[v] = head[b];
            if head[b] >= 0 { prev[head[b] as usize] = v as i32; }
            head[b] = v as i32;
            bucket_of[v] = b as i32;
            if b < min_bucket { min_bucket = b; }
        }};
    }
    macro_rules! touch {
        ($v:expr) => {{
            let v = $v;
            if v != xv && !dead[v] {
                unlink!(v);
                link!(v);
            }
        }};
    }
    for v in 0..vars {
        if v != xv {
            link!(v);
        }
    }
    let mut list: Vec<i32> = Vec::with_capacity(64);
    loop {
        while min_bucket <= max_count && head[min_bucket] < 0 {
            min_bucket += 1;
        }
        if min_bucket > max_count {
            break;
        }
        let v = head[min_bucket] as usize;
        unlink!(v);
        dead[v] = true;
        let c = occ[v].size;
        if c == 0 {
            continue;
        }
        let rs = occ[v].as_slice();
        let mut r = rs[0] as usize;
        for &q in &rs[1..] {
            if len[q as usize] < len[r] {
                r = q as usize;
            }
        }
        list.clear();
        list.extend(rs.iter().copied().filter(|&q| q as usize != r));
        let rb = r * CAP;
        let lr = len[r] as usize;
        let mut a = 0;
        for j in 0..lr {
            if tv[rb + j] as usize == v {
                a = tc[rb + j];
            }
        }
        for &i in &list {
            let i = i as usize;
            let eb = i * CAP;
            let mut le = len[i] as usize;
            let mut bcoef = 0;
            for j in 0..le {
                if tv[eb + j] as usize == v {
                    bcoef = tc[eb + j];
                }
            }
            for j in 0..le {
                tc[eb + j] = mulmod(tc[eb + j], a);
            }
            for k in 0..lr {
                let var = tv[rb + k];
                let d = mulmod(bcoef, tc[rb + k]);
                let mut j = 0;
                while j < le && tv[eb + j] != var {
                    j += 1;
                }
                if j == le {
                    if d != 0 {
                        assert!(le < CAP, "row too long");
                        tv[eb + le] = var;
                        tc[eb + le] = P - d;
                        le += 1;
                        occ[var as usize].push(i as i32);
                        touch!(var as usize);
                    }
                } else {
                    tc[eb + j] = submod(tc[eb + j], d);
                    if tc[eb + j] == 0 {
                        le -= 1;
                        tv[eb + j] = tv[eb + le];
                        tc[eb + j] = tc[eb + le];
                        occ[var as usize].remove(i as i32);
                        touch!(var as usize);
                    }
                }
            }
            len[i] = le as u8;
            rhs_x[i] = submod(mulmod(rhs_x[i], a), mulmod(bcoef, rhs_x[r]));
            rhs_y[i] = submod(mulmod(rhs_y[i], a), mulmod(bcoef, rhs_y[r]));
        }
        for j in 0..lr {
            let var = tv[rb + j] as usize;
            occ[var].remove(r as i32);
            touch!(var);
        }
        len[r] = 0;
    }
    for r in 0..rows {
        if len[r] == 1 && tv[r * CAP] as usize == xv {
            let inv = powmod(tc[r * CAP], P - 2);
            return Some((symmetric(mulmod(rhs_x[r], inv)) + px[id], symmetric(mulmod(rhs_y[r], inv)) + py[id]));
        }
    }
    None
}

pub fn part2(inp: &Input) -> String {
    let id = inp.find("X").expect("no X");
    let (x, y) = solve(inp, id).expect("X is not determined");
    format!("{x},{y}")
}

#[cfg(test)]
mod tests {
    use super::*;

    const EXAMPLE: &str = "A is at 10606,13707\nB is +17,-161 from A\nC is -91,+60 from D\nE is at 10379,13888\n\
                           G is +0,-0 from H\nSHOVEL is between F and C\nF is at 9960,13817\nD is between E and B\n";
    const BACKWARDS: &str = "M is between P and Q\nP is +2,+0 from Q\nM is at 5,5\nX is -1,+3 from Q\nZ is between X and UNKNOWN\n";

    #[test]
    fn examples() {
        let inp = parse(EXAMPLE.as_bytes());
        let pos = resolve(&inp);
        let at = |n: &str| pos[inp.find(n).unwrap()];
        assert_eq!(at("B"), Some((10623, 13546)));
        assert_eq!(at("D"), Some((10501, 13717)));
        assert_eq!(at("C"), Some((10410, 13777)));
        assert_eq!(at("G"), None);
        assert_eq!(part1(&inp), "10185,13797");
        for n in ["A", "B", "C", "D", "E", "F", "G", "H", "SHOVEL"] {
            assert_eq!(solve(&inp, inp.find(n).unwrap()), at(n), "{n}");
        }
        let back = parse(BACKWARDS.as_bytes());
        assert_eq!(resolve(&back)[back.find("X").unwrap()], None);
        assert_eq!(part2(&back), "3,8");
        assert_eq!(solve(&back, back.find("Z").unwrap()), None);
        assert_eq!(back.find("NOPE"), None);
        let long = parse(b"ABCDEFGHIJKLM is at 1,2\nABCDEFGHI is +2,+2 from ABCDEFGHIJKLM\nX is between ABCDEFGHI and ABCDEFGHIJKLM\n");
        assert_eq!(part2(&long), "2,3");
        assert_eq!(resolve(&long)[long.find("ABCDEFGHI").unwrap()], Some((3, 4)));
    }

    #[test]
    fn random_manuals() {
        let mut seed = 0x9E37_79B9_7F4A_7C15u64;
        let mut rng = move || {
            seed ^= seed << 13;
            seed ^= seed >> 7;
            seed ^= seed << 17;
            seed
        };
        let name = |i: usize| {
            let mut s = Vec::new();
            let mut v = i + 1;
            while v > 0 {
                s.insert(0, b'A' + ((v - 1) % 26) as u8);
                v = (v - 1) / 26;
            }
            String::from_utf8(s).unwrap()
        };
        for _ in 0..300 {
            let n = 5 + (rng() % 120) as usize;
            let mut all: Vec<(i64, i64)> = (0..n).map(|_| ((rng() % 2000) as i64 * 2, (rng() % 2000) as i64 * 2)).collect();
            let mut text = String::new();
            let rules = n + (rng() as usize % n);
            for _ in 0..rules {
                let t = rng() as usize % all.len();
                let kind = rng() % 10;
                if kind == 0 {
                    text += &format!("{} is at {},{}\n", name(t), all[t].0, all[t].1);
                } else if kind < 5 {
                    let a = rng() as usize % all.len();
                    let (dx, dy) = (all[t].0 - all[a].0, all[t].1 - all[a].1);
                    text += &format!("{} is {:+},{:+} from {}\n", name(t), dx, dy, name(a));
                } else {
                    let a = rng() as usize % all.len();
                    let b = rng() as usize % all.len();
                    if (all[a].0 + all[b].0) % 2 != 0 || (all[a].1 + all[b].1) % 2 != 0 {
                        continue;
                    }
                    all.push(((all[a].0 + all[b].0) / 2, (all[a].1 + all[b].1) / 2));
                    text += &format!("{} is between {} and {}\n", name(all.len() - 1), name(a), name(b));
                }
            }
            let g = parse(text.as_bytes());
            let fwd = resolve(&g);
            for (i, &p) in all.iter().enumerate() {
                let Some(id) = g.find(&name(i)) else { continue };
                if let Some(f) = fwd[id] {
                    assert_eq!(f, p);
                }
                let s = solve(&g, id);
                if let Some(s) = s {
                    assert_eq!(s, p);
                }
                if fwd[id].is_some() {
                    assert!(s.is_some());
                }
            }
        }
    }
}
