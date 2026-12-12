//! Day 12: Unfathomable Workshop (optimized set).
//!
//! Same model as the baseline: every room type gets a symmetric 4x4 door-to-door distance matrix per level (level 0
//! by BFS in the mundane diagram, level k from the level k-1 matrices over the n x n grid of sub-blocks). Level k is
//! computed differently:
//!
//! 1. Structure once, weights per level. Which door pairs of a sub-block are connected (a 6-bit pattern per room)
//!    does not depend on the distances, so each room's graph is built once per pattern: one node per doorway
//!    between neighbouring sub-blocks ("door point") plus the block's four doors, an edge per connected door pair
//!    of a sub-block (weight = matrix entry + 1 for the step through the next doorway; one too many per path,
//!    subtracted at the end). Outer doorways other than the middle ones are dropped (triangle inequality), dead
//!    ends are peeled off, chains of degree-2 door points become single edges whose weight is a sum of matrix
//!    entries (a list of term indices). 688 door points -> about 145 junctions and 236 edges.
//! 2. Shortest-path trees are reused: Dijkstra runs only when there is no tree yet or the old tree fails its
//!    certificate (distances recomputed along the tree with the new weights, every non-tree edge checked both ways).
//! 3. Symmetry: only sources Top, Bottom, Left run, only for connected pairs; the top level needs only root
//!    Left -> Right; rooms not used below the root are skipped.

pub const INF: i64 = i64::MAX / 4;
pub const EXPANSIONS: usize = 8;

const PAIR: [[i32; 4]; 4] = [[-1, 0, 1, 2], [0, -1, 3, 4], [1, 3, -1, 5], [2, 4, 5, -1]];
const DI: [i32; 4] = [-1, 1, 0, 0];
const DJ: [i32; 4] = [0, 0, -1, 1];
const FACING: [usize; 4] = [1, 0, 3, 2];

/// All room types in flat arrays: room r's grid of room indices is `names[r*n*n..]`, its mundane diagram
/// `open[r*n*n..]` (1 = floor); `root` = index of room 'T'.
pub struct Input {
    pub rooms: usize,
    pub n: usize,
    pub root: Option<usize>,
    pub names: Vec<u8>,
    pub open: Vec<u8>,
}

fn is_space(c: u8) -> bool {
    c == b' ' || c == b'\r' || c == b'\t'
}

pub fn parse(data: &[u8]) -> Input {
    let mut rooms: Vec<(u8, Vec<&[u8]>)> = Vec::with_capacity(64);
    for raw in data.split(|&c| c == b'\n') {
        let (mut a, mut b) = (0, raw.len());
        while a < b && is_space(raw[a]) {
            a += 1;
        }
        while b > a && is_space(raw[b - 1]) {
            b -= 1;
        }
        let line = &raw[a..b];
        if line.len() >= 7 && line.starts_with(b"Room \"") {
            rooms.push((line[6], Vec::with_capacity(64)));
        } else if !line.is_empty() {
            if let Some(r) = rooms.last_mut() {
                r.1.push(line);
            }
        }
    }
    let count = rooms.len();
    let n = rooms.first().map_or(0, |r| r.1.len() / 2);
    let nn = n * n;
    let mut index = [u8::MAX; 256];
    for (r, room) in rooms.iter().enumerate() {
        index[room.0 as usize] = r as u8;
    }
    let root = (index[b'T' as usize] != u8::MAX).then(|| index[b'T' as usize] as usize);
    let mut names = vec![0u8; count * nn];
    let mut open = vec![0u8; count * nn];
    for (r, (_, lines)) in rooms.iter().enumerate() {
        assert!(lines.len() == 2 * n, "rooms of different sizes");
        for i in 0..n {
            assert!(lines[i].len() == n && lines[n + i].len() == n, "non-square room");
            for j in 0..n {
                let q = index[lines[i][j] as usize];
                assert!(q != u8::MAX, "unknown room name");
                names[r * nn + i * n + j] = q;
                open[r * nn + i * n + j] = (lines[n + i][j] == b'.') as u8;
            }
        }
    }
    Input { rooms: count, n, root, names, open }
}

#[derive(Default)]
struct Tree {
    valid: bool,
    ord_v: Vec<i32>, // nodes in Dijkstra order (without the source), parent, parent edge
    ord_p: Vec<i32>,
    ord_e: Vec<i32>,
    non_tree: Vec<i32>,
}

#[derive(Default)]
struct Graph {
    built: bool,
    pat: Vec<u8>,
    junctions: usize,
    term: [usize; 4],
    comp: [i32; 4],
    out_pattern: u8,
    eu: Vec<i32>,
    ev: Vec<i32>,
    toff: Vec<i32>,
    terms: Vec<i16>,
    pre: Vec<i64>,
    aoff: Vec<i32>,
    anb: Vec<i32>,
    aed: Vec<i32>,
    tree: [Tree; 3],
    w: Vec<i64>,
}

#[derive(Default)]
struct Scratch {
    eu: Vec<i32>,
    ev: Vec<i32>,
    toff: Vec<i32>,
    terms: Vec<i16>,
}

struct Solver<'a> {
    scr: Scratch,
    inp: &'a Input,
    n: usize,
    nn: usize,
    distinct: Vec<Vec<u8>>,
    graphs: Vec<Graph>,
    d: usize,
    term_dp: [usize; 4],
    nb: Vec<i32>,
    nt: Vec<i16>,
    cnt: Vec<u8>,
    is_term: Vec<u8>,
    dp_of: Vec<i32>,
    deg: Vec<i8>,
    dead: Vec<u8>,
    jid: Vec<i32>,
    stack: Vec<i32>,
    jnode: Vec<i32>,
    comp_of: Vec<i32>,
    dist: Vec<i64>,
    par: Vec<i32>,
    ped: Vec<i32>,
    is_tree: Vec<u8>,
    pheap: Vec<u64>,
    heap: std::collections::BinaryHeap<std::cmp::Reverse<(i64, i32)>>,
}

impl<'a> Solver<'a> {
    fn new(inp: &'a Input) -> Self {
        let (n, r_count) = (inp.n, inp.rooms);
        let nn = n * n;
        let mut distinct = vec![Vec::new(); r_count];
        let mut seen = vec![false; r_count];
        for (r, list) in distinct.iter_mut().enumerate() {
            seen.iter_mut().for_each(|s| *s = false);
            for &q in &inp.names[r * nn..(r + 1) * nn] {
                if !seen[q as usize] {
                    seen[q as usize] = true;
                    list.push(q);
                }
            }
        }
        let h = n * (n - 1);
        let d = 2 * h + 4;
        let term_dp = [2 * h, 2 * h + 1, 2 * h + 2, 2 * h + 3];
        let m = n / 2;
        let mut dp_of = vec![-1i32; 4 * nn];
        for i in 0..n {
            for j in 0..n {
                let c = i * n + j;
                let t = |k: usize, cond: bool| if cond { term_dp[k] as i32 } else { -1 };
                dp_of[c * 4] = if i > 0 { (h + (i - 1) * n + j) as i32 } else { t(0, j == m) };
                dp_of[c * 4 + 1] = if i < n - 1 { (h + i * n + j) as i32 } else { t(1, j == m) };
                dp_of[c * 4 + 2] = if j > 0 { (i * (n - 1) + j - 1) as i32 } else { t(2, i == m) };
                dp_of[c * 4 + 3] = if j < n - 1 { (i * (n - 1) + j) as i32 } else { t(3, i == m) };
            }
        }
        let mut is_term = vec![0u8; d];
        for &t in &term_dp {
            is_term[t] = 1;
        }
        Solver {
            scr: Scratch {
                eu: Vec::with_capacity(3 * d),
                ev: Vec::with_capacity(3 * d),
                toff: Vec::with_capacity(3 * d + 1),
                terms: Vec::with_capacity(3 * d),
            },
            inp,
            n,
            nn,
            distinct,
            graphs: (0..r_count).map(|_| Graph::default()).collect(),
            d,
            term_dp,
            nb: vec![0; 6 * d],
            nt: vec![0; 6 * d],
            cnt: vec![0; d],
            is_term,
            dp_of,
            deg: vec![0; d],
            dead: vec![0; d],
            jid: vec![0; d],
            stack: Vec::with_capacity(d),
            jnode: Vec::with_capacity(d),
            comp_of: Vec::with_capacity(d),
            dist: Vec::new(),
            par: Vec::new(),
            ped: Vec::new(),
            is_tree: Vec::new(),
            pheap: Vec::new(),
            heap: std::collections::BinaryHeap::new(),
        }
    }

    /// Level 0: BFS in the mundane diagram from doors Top, Bottom, Left (targets > source), early exit.
    fn mundane(&self, r: usize, w: &mut [i64], pattern: &mut u8) {
        let (n, nn) = (self.n, self.nn);
        let s = n + 2;
        let m = n / 2;
        let mut open = vec![0u8; s * s];
        let o = &self.inp.open[r * nn..(r + 1) * nn];
        for i in 0..n {
            for j in 0..n {
                open[(i + 1) * s + j + 1] = o[i * n + j];
            }
        }
        let door = [s + m + 1, n * s + m + 1, (m + 1) * s + 1, (m + 1) * s + n];
        let mut d = vec![-1i32; s * s];
        let mut q = vec![0usize; s * s];
        *pattern = 0;
        w.iter_mut().for_each(|x| *x = INF);
        let off = [s.wrapping_neg(), s, usize::MAX, 1];
        for a in 0..3 {
            d.iter_mut().for_each(|x| *x = -1);
            let mut left = 3 - a;
            d[door[a]] = 0;
            let (mut qh, mut qt) = (0, 1);
            q[0] = door[a];
            while qh < qt && left > 0 {
                let v = q[qh];
                qh += 1;
                for b in a + 1..4 {
                    let p = PAIR[a][b] as usize;
                    if door[b] == v && w[p] == INF {
                        w[p] = d[v] as i64;
                        *pattern |= 1 << p;
                        left -= 1;
                    }
                }
                for &k in &off {
                    let u = v.wrapping_add(k);
                    if open[u] != 0 && d[u] < 0 {
                        d[u] = d[v] + 1;
                        q[qt] = u;
                        qt += 1;
                    }
                }
            }
        }
    }

    fn build(&mut self, r: usize, pat: &[u8]) {
        let nn = self.nn;
        let d = self.d;
        let names = &self.inp.names[r * nn..(r + 1) * nn];
        let (nb, nt, cnt) = (&mut self.nb, &mut self.nt, &mut self.cnt);
        cnt.iter_mut().for_each(|c| *c = 0);
        for c in 0..nn {
            let bits = pat[names[c] as usize];
            if bits == 0 {
                continue;
            }
            let base = names[c] as i32 * 6;
            let dp = &self.dp_of[c * 4..c * 4 + 4];
            for a in 0..4 {
                for b in a + 1..4 {
                    let p = PAIR[a][b];
                    let (x, y) = (dp[a], dp[b]);
                    if (bits >> p) & 1 != 0 && x >= 0 && y >= 0 {
                        let (x, y) = (x as usize, y as usize);
                        let term = (base + p) as i16;
                        nb[6 * x + cnt[x] as usize] = y as i32;
                        nt[6 * x + cnt[x] as usize] = term;
                        cnt[x] += 1;
                        nb[6 * y + cnt[y] as usize] = x as i32;
                        nt[6 * y + cnt[y] as usize] = term;
                        cnt[y] += 1;
                    }
                }
            }
        }
        // peel dead ends (degree <= 1, not a door of the block)
        let (deg, dead, jid, stack, is_term) = (&mut self.deg, &mut self.dead, &mut self.jid, &mut self.stack, &self.is_term);
        stack.clear();
        for v in 0..d {
            deg[v] = cnt[v] as i8;
            dead[v] = 0;
            jid[v] = -1;
            if cnt[v] <= 1 && is_term[v] == 0 {
                stack.push(v as i32);
            }
        }
        while let Some(v) = stack.pop() {
            let v = v as usize;
            if dead[v] != 0 {
                continue;
            }
            dead[v] = 1;
            for k in 0..cnt[v] as usize {
                let u = nb[6 * v + k] as usize;
                if dead[u] == 0 {
                    deg[u] -= 1;
                    if deg[u] <= 1 && is_term[u] == 0 {
                        stack.push(u as i32);
                    }
                }
            }
        }
        // walk the chains outward from the doors (see the C++ version for the bookkeeping)
        // built in the solver's scratch vectors, copied into the graph at their exact size
        let sc = &mut self.scr;
        sc.toff.clear();
        sc.terms.clear();
        sc.eu.clear();
        sc.ev.clear();
        sc.toff.push(0);
        let (jnode, comp_of) = (&mut self.jnode, &mut self.comp_of);
        jnode.clear();
        comp_of.clear();
        for t in 0..4 {
            let td = self.term_dp[t];
            if jid[td] >= 0 {
                continue;
            }
            jid[td] = jnode.len() as i32;
            jnode.push(td as i32);
            comp_of.push(t as i32);
            let mut qi = jnode.len() - 1;
            while qi < jnode.len() {
                let un = jnode[qi] as usize;
                let ju = qi as i32;
                for k0 in 0..cnt[un] as usize {
                    let mut cur = nb[6 * un + k0] as usize;
                    if dead[cur] != 0 || jid[cur] == -2 {
                        continue;
                    }
                    let mark = sc.terms.len();
                    sc.terms.push(nt[6 * un + k0]);
                    let mut prev = un;
                    let mut interior = false;
                    while jid[cur] == -1 && deg[cur] == 2 && is_term[cur] == 0 {
                        jid[cur] = -2;
                        interior = true;
                        let mut k = 0;
                        loop {
                            let x = nb[6 * cur + k] as usize;
                            if dead[x] == 0 && x != prev {
                                break;
                            }
                            k += 1;
                        }
                        sc.terms.push(nt[6 * cur + k]);
                        prev = cur;
                        cur = nb[6 * cur + k] as usize;
                    }
                    if jid[cur] < 0 {
                        jid[cur] = jnode.len() as i32;
                        jnode.push(cur as i32);
                        comp_of.push(t as i32);
                    }
                    let jw = jid[cur];
                    if jw != ju && (interior || ju < jw) {
                        sc.eu.push(ju);
                        sc.ev.push(jw);
                        sc.toff.push(sc.terms.len() as i32);
                    } else {
                        sc.terms.truncate(mark);
                    }
                }
                qi += 1;
            }
        }
        let g = &mut self.graphs[r];
        g.eu.clear();
        g.eu.extend_from_slice(&sc.eu);
        g.ev.clear();
        g.ev.extend_from_slice(&sc.ev);
        g.toff.clear();
        g.toff.extend_from_slice(&sc.toff);
        g.terms.clear();
        g.terms.extend_from_slice(&sc.terms);
        g.junctions = jnode.len();
        for t in 0..4 {
            g.term[t] = jid[self.term_dp[t]] as usize;
            g.comp[t] = comp_of[g.term[t]];
        }
        g.out_pattern = 0;
        for a in 0..4 {
            for b in a + 1..4 {
                if g.comp[a] == g.comp[b] {
                    g.out_pattern |= 1 << PAIR[a][b];
                }
            }
        }
        let (e_count, j) = (g.eu.len(), g.junctions);
        g.aoff.clear();
        g.aoff.resize(j + 1, 0);
        for e in 0..e_count {
            g.aoff[g.eu[e] as usize + 1] += 1;
            g.aoff[g.ev[e] as usize + 1] += 1;
        }
        for v in 0..j {
            g.aoff[v + 1] += g.aoff[v];
        }
        g.anb.resize(2 * e_count, 0);
        g.aed.resize(2 * e_count, 0);
        let mut fill: Vec<i32> = g.aoff[..j].to_vec();
        for e in 0..e_count {
            let (u, v) = (g.eu[e] as usize, g.ev[e] as usize);
            g.anb[fill[u] as usize] = v as i32;
            g.aed[fill[u] as usize] = e as i32;
            fill[u] += 1;
            g.anb[fill[v] as usize] = u as i32;
            g.aed[fill[v] as usize] = e as i32;
            fill[v] += 1;
        }
        g.w.resize(e_count, 0);
        g.pre.resize(g.terms.len() + 1, 0);
        for t in g.tree.iter_mut() {
            t.valid = false;
        }
        g.pat.clear();
        g.pat.extend(self.distinct[r].iter().map(|&q| pat[q as usize]));
        g.built = true;
    }

    /// Dijkstra over the contracted graph, recording the shortest-path tree. Heap entries are packed into one u64
    /// (distance << bits | node) when the total edge weight allows it, else (distance, node) pairs.
    fn dijkstra(&mut self, r: usize, s: usize, total_weight: i64) {
        let g = &mut self.graphs[r];
        let (j, e_count) = (g.junctions, g.eu.len());
        let dist = &mut self.dist;
        dist.clear();
        dist.resize(j, INF);
        self.par.resize(j, 0);
        self.ped.resize(j, 0);
        let (par, ped) = (&mut self.par, &mut self.ped);
        let t = &mut g.tree[s];
        t.ord_v.clear();
        t.ord_p.clear();
        t.ord_e.clear();
        t.non_tree.clear();
        let src = g.term[s];
        dist[src] = 0;
        let (aoff, anb, aed, w) = (&g.aoff, &g.anb, &g.aed, &g.w);
        let bits = usize::BITS - j.leading_zeros();
        if total_weight < (1i64 << (62 - bits)) {
            let h = &mut self.pheap;
            h.clear();
            let mask = (1u64 << bits) - 1;
            let push = |h: &mut Vec<u64>, d: i64, v: usize| {
                let key = (d as u64) << bits | v as u64;
                let mut i = h.len();
                h.push(key);
                while i > 0 {
                    let p = (i - 1) >> 1;
                    if h[p] <= key {
                        break;
                    }
                    h[i] = h[p];
                    i = p;
                }
                h[i] = key;
            };
            push(h, 0, src);
            while !h.is_empty() {
                let top = h[0];
                let last = h.pop().unwrap();
                let size = h.len();
                if size > 0 {
                    let mut i = 0;
                    loop {
                        let mut c = 2 * i + 1;
                        if c >= size {
                            break;
                        }
                        if c + 1 < size && h[c + 1] < h[c] {
                            c += 1;
                        }
                        if h[c] >= last {
                            break;
                        }
                        h[i] = h[c];
                        i = c;
                    }
                    h[i] = last;
                }
                let v = (top & mask) as usize;
                let d = (top >> bits) as i64;
                if d != dist[v] {
                    continue;
                }
                if v != src {
                    t.ord_v.push(v as i32);
                    t.ord_p.push(par[v]);
                    t.ord_e.push(ped[v]);
                }
                for k in aoff[v] as usize..aoff[v + 1] as usize {
                    let (u, e) = (anb[k] as usize, aed[k] as usize);
                    let nd = d + w[e];
                    if nd < dist[u] {
                        dist[u] = nd;
                        par[u] = v as i32;
                        ped[u] = e as i32;
                        push(h, nd, u);
                    }
                }
            }
        } else {
            use std::cmp::Reverse;
            let heap = &mut self.heap;
            heap.clear();
            heap.push(Reverse((0, src as i32)));
            while let Some(Reverse((d, v))) = heap.pop() {
                let v = v as usize;
                if d != dist[v] {
                    continue;
                }
                if v != src {
                    t.ord_v.push(v as i32);
                    t.ord_p.push(par[v]);
                    t.ord_e.push(ped[v]);
                }
                for k in aoff[v] as usize..aoff[v + 1] as usize {
                    let (u, e) = (anb[k] as usize, aed[k] as usize);
                    let nd = d + w[e];
                    if nd < dist[u] {
                        dist[u] = nd;
                        par[u] = v as i32;
                        ped[u] = e as i32;
                        heap.push(Reverse((nd, u as i32)));
                    }
                }
            }
        }
        let is_tree = &mut self.is_tree;
        is_tree.clear();
        is_tree.resize(e_count, 0);
        for &e in &t.ord_e {
            is_tree[e as usize] = 1;
        }
        for e in 0..e_count {
            if is_tree[e] == 0 && dist[g.eu[e] as usize] < INF {
                t.non_tree.push(e as i32);
            }
        }
        t.valid = true;
    }

    /// Distances from door s along the stored tree into self.dist; false if the certificate fails.
    fn eval_tree(&mut self, r: usize, s: usize) -> bool {
        let g = &self.graphs[r];
        let t = &g.tree[s];
        let d = &mut self.dist;
        let w = &g.w;
        d[g.term[s]] = 0;
        for i in 0..t.ord_v.len() {
            d[t.ord_v[i] as usize] = d[t.ord_p[i] as usize] + w[t.ord_e[i] as usize];
        }
        let mut ok = true;
        for &e in &t.non_tree {
            let e = e as usize;
            let (a, b, x) = (d[g.eu[e] as usize], d[g.ev[e] as usize], w[e]);
            ok &= (a + x >= b) & (b + x >= a);
        }
        ok
    }

    fn expand(&mut self, r: usize, w1: &[i64], pprev: &[u8], out: &mut [i64], pattern: &mut u8, src_mask: u32) {
        let g = &self.graphs[r];
        let same = g.built && self.distinct[r].iter().zip(&g.pat).all(|(&q, &p)| pprev[q as usize] == p);
        if !same {
            self.build(r, pprev);
        }
        let g = &mut self.graphs[r];
        // edge weights: gather (matrix entry + 1) of every hop, prefix-sum, difference per chain
        let mut acc = 0i64;
        g.pre[0] = 0;
        for (k, &tm) in g.terms.iter().enumerate() {
            acc += w1[tm as usize];
            g.pre[k + 1] = acc;
        }
        for e in 0..g.eu.len() {
            g.w[e] = g.pre[g.toff[e + 1] as usize] - g.pre[g.toff[e] as usize];
        }
        let total = acc;
        if self.dist.len() < g.junctions {
            self.dist.resize(g.junctions, INF);
        }
        *pattern = g.out_pattern;
        out.iter_mut().for_each(|x| *x = INF);
        let (comp, term) = (g.comp, g.term);
        for s in 0..3 {
            if (src_mask >> s) & 1 == 0 || !(s + 1..4).any(|t| comp[t] == comp[s]) {
                continue;
            }
            let valid = self.graphs[r].tree[s].valid;
            if !valid || !self.eval_tree(r, s) {
                self.dijkstra(r, s, total);
            }
            for t in s + 1..4 {
                if comp[t] == comp[s] {
                    out[PAIR[s][t] as usize] = self.dist[term[t]] - 1;
                }
            }
        }
    }

    fn run(&mut self, expansions: usize) -> i64 {
        let rc = self.inp.rooms;
        let root = self.inp.root.unwrap();
        let levels = expansions + 1;
        let mut need = vec![vec![false; rc]; levels + 1];
        need[levels][root] = true;
        for k in (1..=levels).rev() {
            for r in 0..rc {
                if need[k][r] {
                    for &q in &self.distinct[r] {
                        need[k - 1][q as usize] = true;
                    }
                }
            }
        }
        let mut wa = vec![INF; 6 * rc];
        let mut wb = vec![INF; 6 * rc];
        let mut w1 = vec![0i64; 6 * rc];
        let mut pa = vec![0u8; rc];
        let mut pb = vec![0u8; rc];
        for r in 0..rc {
            if need[0][r] {
                self.mundane(r, &mut wa[6 * r..6 * r + 6], &mut pa[r]);
            }
        }
        for k in 1..=levels {
            let mask = if k == levels { 0b100 } else { 0b111 }; // top level: only Left -> Right
            for i in 0..6 * rc {
                w1[i] = wa[i] + 1;
            }
            for r in 0..rc {
                if need[k][r] {
                    self.expand(r, &w1, &pa, &mut wb[6 * r..6 * r + 6], &mut pb[r], mask);
                }
            }
            std::mem::swap(&mut wa, &mut wb);
            std::mem::swap(&mut pa, &mut pb);
        }
        let d = wa[6 * root + 5];
        if d < INF { d } else { -1 }
    }
}

/// The baseline algorithm (Dijkstra over all 4n^2 (sub-block, side) nodes): reference for the tests and the
/// fallback for inputs with a walled-up doorway.
pub fn solve_reference(inp: &Input, expansions: usize) -> i64 {
    let Some(root) = inp.root else { return -1 };
    let (n, rc) = (inp.n, inp.rooms);
    let (nn, m) = (n * n, n / 2);
    let doors = [(0, m), (n - 1, m), (m, 0), (m, n - 1)];
    let mut dist = vec![[[INF; 4]; 4]; rc];
    for r in 0..rc {
        let o = &inp.open[r * nn..(r + 1) * nn];
        for a in 0..4 {
            let mut d = vec![INF; nn];
            let mut q = std::collections::VecDeque::new();
            let s = doors[a].0 * n + doors[a].1;
            d[s] = 0;
            q.push_back(s);
            while let Some(v) = q.pop_front() {
                for k in 0..4 {
                    let (i, j) = ((v / n) as i32 + DI[k], (v % n) as i32 + DJ[k]);
                    if i >= 0 && i < n as i32 && j >= 0 && j < n as i32 {
                        let u = i as usize * n + j as usize;
                        if o[u] != 0 && d[u] == INF {
                            d[u] = d[v] + 1;
                            q.push_back(u);
                        }
                    }
                }
            }
            for b in 0..4 {
                dist[r][a][b] = d[doors[b].0 * n + doors[b].1];
            }
        }
    }
    let entry = [m * 4, ((n - 1) * n + m) * 4 + 1, (m * n) * 4 + 2, (m * n + n - 1) * 4 + 3];
    for _ in 0..=expansions {
        let mut next = vec![[[INF; 4]; 4]; rc];
        for r in 0..rc {
            let names = &inp.names[r * nn..(r + 1) * nn];
            for a in 0..4 {
                let mut best = vec![INF; 4 * nn];
                let mut pq = std::collections::BinaryHeap::new();
                best[entry[a]] = 0;
                pq.push(std::cmp::Reverse((0i64, entry[a])));
                while let Some(std::cmp::Reverse((d, v))) = pq.pop() {
                    if d > best[v] {
                        continue;
                    }
                    let (c, side) = (v / 4, v % 4);
                    let inner = dist[names[c] as usize][side];
                    let mut relax = |u: usize, nd: i64| {
                        if nd < best[u] {
                            best[u] = nd;
                            pq.push(std::cmp::Reverse((nd, u)));
                        }
                    };
                    for o in 0..4 {
                        if o != side && inner[o] < INF {
                            relax(c * 4 + o, d + inner[o]);
                        }
                    }
                    let (i, j) = ((c / n) as i32 + DI[side], (c % n) as i32 + DJ[side]);
                    if i >= 0 && i < n as i32 && j >= 0 && j < n as i32 {
                        relax((i as usize * n + j as usize) * 4 + FACING[side], d + 1);
                    }
                }
                for b in 0..4 {
                    next[r][a][b] = best[entry[b]];
                }
            }
        }
        dist = next;
    }
    let d = dist[root][2][3];
    if d < INF { d } else { -1 }
}

/// Fewest steps across the map after the given number of recursive expansions (-1 if there is no path).
pub fn solve(inp: &Input, expansions: usize) -> i64 {
    if inp.root.is_none() || inp.n == 0 {
        return -1;
    }
    let (n, nn) = (inp.n, inp.n * inp.n);
    let m = n / 2;
    let doors = [m, (n - 1) * n + m, m * n, m * n + n - 1];
    if (0..inp.rooms).any(|r| doors.iter().any(|&d| inp.open[r * nn + d] == 0)) {
        return solve_reference(inp, expansions);
    }
    Solver::new(inp).run(expansions)
}

pub fn part1(input: &Input) -> i64 {
    solve(input, EXPANSIONS)
}

/// Day 12 has no second puzzle (the last star is awarded for all the others).
pub fn part2(_input: &Input) -> i64 {
    0
}

#[cfg(test)]
mod tests {
    use super::*;

    const EXAMPLE: &str = "Room \"T\":\n\n92tt9\n2929t\nTTt2T\nttt29\n99t9t\n\n##.##\n##..#\n..#..\n#...#\n##.##\n\n\n\
Room \"t\":\n\nt9tt9\n9t2tt\nt9t9t\ntt22t\n9tt29\n\n##.##\n##..#\n..#..\n#..##\n##.##\n\n\n\
Room \"9\":\n\n92229\nttt9t\nt2ttt\nt9t29\n9tt9t\n\n##.##\n###.#\n..#..\n#.###\n##.##\n\n\n\
Room \"2\":\n\n92299\n222t2\n222t2\n9t222\n29229\n\n##.##\n#..##\n..#..\n##..#\n##.##\n";

    #[test]
    fn example() {
        let rooms = parse(EXAMPLE.as_bytes());
        assert_eq!(solve(&rooms, 0), 40);
        assert_eq!(solve(&rooms, 1), 222);
        assert_eq!(solve(&rooms, 2), 1168);
        assert_eq!(solve(&rooms, 3), 6006);
        assert_eq!(part1(&rooms), 19472200);
        assert_eq!(solve_reference(&rooms, EXPANSIONS), 19472200);
    }

    /// Random workshops (doorways open, interior floor with probability p) against the baseline algorithm.
    #[test]
    fn random_against_reference() {
        let mut state = 12u64;
        let mut rnd = move || {
            state ^= state << 13;
            state ^= state >> 7;
            state ^= state << 17;
            state
        };
        let alphabet = b"TabcdefgXYZ";
        for trial in 0..300usize {
            let (rc, n) = (1 + trial % 5, 3 + 2 * (trial % 4));
            let p = 0.45 + 0.08 * (trial % 7) as f64;
            let m = n / 2;
            let mut text = String::new();
            for r in 0..rc {
                text += &format!("Room \"{}\":\n\n", alphabet[r] as char);
                for _ in 0..n {
                    for _ in 0..n {
                        text.push(alphabet[(rnd() % rc as u64) as usize] as char);
                    }
                    text.push('\n');
                }
                text.push('\n');
                for i in 0..n {
                    for j in 0..n {
                        let border = i == 0 || i == n - 1 || j == 0 || j == n - 1;
                        let door = if i == 0 || i == n - 1 { j == m } else { (j == 0 || j == n - 1) && i == m };
                        let floor = (rnd() % 1_000_000) as f64 / 1e6 < p;
                        text.push(if door || (!border && floor) { '.' } else { '#' });
                    }
                    text.push('\n');
                }
                text += "\n\n";
            }
            let inp = parse(text.as_bytes());
            let max_level = if n <= 5 { 8 } else { 4 };
            for k in 0..=max_level {
                assert_eq!(solve(&inp, k), solve_reference(&inp, k), "trial {trial} level {k}");
            }
        }
    }
}
