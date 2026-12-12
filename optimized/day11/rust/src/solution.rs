//! Day 11 (optimized set): Sprawling Warehouse.
//!
//! Part 2 walks the program backwards from the output interval `[2026, 2026]`, keeping the set of values as a list
//! of closed intervals that is always sorted, disjoint and non-adjacent. With that invariant every backward step is
//! linear in the number of intervals:
//! * unconditional add: every interval is shifted by `-X` (order preserved);
//! * unconditional reflect: every interval becomes `[X - hi, X - lo]`, in reversed order (order reversed);
//! * conditional: the preimages from the "taken" region and the originals from the "skipped" region are two
//!   individually ordered streams on opposite sides of `Y`, so they are written one after the other and only the
//!   single junction between them can be adjacent (merged there). The needed source range is found by binary
//!   search; for a reflection only that range is transformed.
//!
//! Consecutive unconditional instructions are fused into one backward map during parsing. The two scratch buffers
//! are kept (capacity only) between calls so they are not allocated and zero-filled on every call.

/// One instruction: `acc = acc + X` or `acc = X - acc`, executed only if the condition holds.
#[derive(Debug, Clone, Copy)]
pub struct Instruction {
    pub x: i64,
    pub y: i64,
    pub reflect: bool,
    /// 0 = always, 1 = `acc < Y`, 2 = `acc > Y`.
    pub cond: u8,
}

/// A backward step: consecutive unconditional instructions are composed into one shift `v -> v + a`
/// or one reflection `v -> c - v`.
#[derive(Debug, Clone, Copy)]
pub struct Step {
    /// shift amount / reflection constant (unconditional) or `X` (conditional)
    pub a: i64,
    /// `Y` (conditional)
    pub b: i64,
    pub reflect: bool,
    pub cond: u8,
}

/// The parsed program and its fused backward steps.
#[derive(Debug, Default)]
pub struct Input {
    pub program: Vec<Instruction>,
    pub backward: Vec<Step>,
    pub ok: bool,
}

/// Closed interval; `NEG_INF` / `POS_INF` stand for unbounded ends.
#[derive(Debug, Clone, Copy, Default, PartialEq, Eq)]
pub struct Interval {
    pub lo: i64,
    pub hi: i64,
}

pub const ITEM: i64 = 2026;
pub const NEG_INF: i64 = -(1 << 62);
pub const POS_INF: i64 = 1 << 62;

// ---------------------------------------------------------------------------------------------------------
// Parsing

struct Scanner<'a> {
    s: &'a [u8],
    p: usize,
}

impl<'a> Scanner<'a> {
    fn skip(&mut self) {
        while self.p < self.s.len() && matches!(self.s[self.p], b' ' | b'\t' | b'\n' | b'\r' | 0x0c | 0x0b) {
            self.p += 1;
        }
    }
    fn literal(&mut self, c: u8) -> bool {
        self.skip();
        if self.p < self.s.len() && self.s[self.p] == c {
            self.p += 1;
            true
        } else {
            false
        }
    }
    fn word(&mut self, w: &[u8]) -> bool {
        self.skip();
        if self.s[self.p..].starts_with(w) {
            self.p += w.len();
            true
        } else {
            false
        }
    }
    fn integer(&mut self) -> Option<i64> {
        self.skip();
        let mut neg = false;
        if self.p < self.s.len() && (self.s[self.p] == b'-' || self.s[self.p] == b'+') {
            neg = self.s[self.p] == b'-';
            self.p += 1;
        }
        if self.p >= self.s.len() || !self.s[self.p].is_ascii_digit() {
            return None;
        }
        let mut v: u64 = 0;
        while self.p < self.s.len() && self.s[self.p].is_ascii_digit() {
            v = v * 10 + (self.s[self.p] - b'0') as u64;
            self.p += 1;
        }
        Some(if neg { -(v as i64) } else { v as i64 })
    }
}

/// Grammar per instruction: `acc` `=` ( `acc` `+` X | X `-` `acc` ) [ `if` `acc` (`<` | `>`) Y ]
fn parse_program(data: &[u8]) -> Option<Vec<Instruction>> {
    let mut sc = Scanner { s: data, p: 0 };
    let mut out = Vec::new();
    loop {
        sc.skip();
        if sc.p >= data.len() {
            return Some(out);
        }
        if !sc.word(b"acc") || !sc.literal(b'=') {
            return None;
        }
        sc.skip();
        if sc.p >= data.len() {
            return None;
        }
        let (x, reflect) = if data[sc.p] == b'a' {
            if !sc.word(b"acc") || !sc.literal(b'+') {
                return None;
            }
            (sc.integer()?, false)
        } else {
            let x = sc.integer()?;
            if !sc.literal(b'-') || !sc.word(b"acc") {
                return None;
            }
            (x, true)
        };
        let mut cond = 0;
        let mut y = 0;
        sc.skip();
        if sc.p < data.len() && data[sc.p] == b'i' {
            if !sc.word(b"if") || !sc.word(b"acc") {
                return None;
            }
            sc.skip();
            if sc.p >= data.len() || (data[sc.p] != b'<' && data[sc.p] != b'>') {
                return None;
            }
            cond = if data[sc.p] == b'<' { 1 } else { 2 };
            sc.p += 1;
            y = sc.integer()?;
        }
        out.push(Instruction { x, y, reflect, cond });
    }
}

/// Composes the backward maps of consecutive unconditional instructions (last instruction first).
fn build_backward(prog: &[Instruction]) -> Vec<Step> {
    let mut steps = Vec::with_capacity(prog.len());
    let mut i = prog.len();
    while i > 0 {
        i -= 1;
        let ins = prog[i];
        if ins.cond != 0 {
            steps.push(Step { a: ins.x, b: ins.y, reflect: ins.reflect, cond: ins.cond });
            continue;
        }
        // current composed map: v -> v + a (no reflection) or v -> c - v
        let mut refl = ins.reflect;
        let mut a = -ins.x;
        let mut c = ins.x;
        while i > 0 && prog[i - 1].cond == 0 {
            i -= 1;
            let nx = prog[i];
            if !nx.reflect {
                if !refl { a -= nx.x } else { c -= nx.x }
            } else if !refl {
                refl = true;
                c = nx.x - a;
            } else {
                refl = false;
                a = nx.x - c;
            }
        }
        steps.push(Step { a: if refl { c } else { a }, b: 0, reflect: refl, cond: 0 });
    }
    steps
}

pub fn parse(data: &[u8]) -> Input {
    match parse_program(data) {
        Some(program) => {
            let backward = build_backward(&program);
            Input { program, backward, ok: true }
        }
        None => Input::default(),
    }
}

/// Runs the whole program on one starting accumulator value.
pub fn run(input: &Input, mut acc: i64) -> i64 {
    for ins in &input.program {
        let applies = match ins.cond {
            1 => acc < ins.y,
            2 => acc > ins.y,
            _ => true,
        };
        if applies {
            acc = if ins.reflect { ins.x - acc } else { acc + ins.x };
        }
    }
    acc
}

pub fn part1(input: &Input) -> i64 {
    run(input, ITEM)
}

// ---------------------------------------------------------------------------------------------------------
// Backward interval propagation

struct Scratch {
    a: Vec<Interval>,
    b: Vec<Interval>,
}

thread_local! {
    static SCRATCH: std::cell::RefCell<Scratch> = const { std::cell::RefCell::new(Scratch { a: Vec::new(), b: Vec::new() }) };
}

/// first index with hi >= v
#[inline(always)]
fn first_hi_ge(s: &[Interval], v: i64) -> usize {
    s.partition_point(|iv| iv.hi < v)
}

/// number of intervals with lo <= v
#[inline(always)]
fn first_lo_gt(s: &[Interval], v: i64) -> usize {
    s.partition_point(|iv| iv.lo <= v)
}

/// Writes the backward image of `s` under a conditional step into `d`; returns (count, left stream length).
fn conditional_step(s: &[Interval], d: &mut [Interval], st: &Step) -> (usize, usize) {
    let k = s.len();
    let (x, y) = (st.a, st.b);
    let mut n = 0;
    let left;
    if st.cond == 1 {
        // left = taken region (-inf, y-1]: preimages; right = skipped region [y, +inf): originals
        let thi = y - 1;
        if !st.reflect {
            // mapped = s - x (ascending); prefix with mapped.lo <= thi <=> lo <= thi + x
            let j = first_lo_gt(s, thi + x);
            for q in 0..j {
                d[n] = Interval { lo: s[q].lo - x, hi: s[q].hi - x };
                n += 1;
            }
            if j > 0 && d[n - 1].hi > thi {
                d[n - 1].hi = thi;
            }
        } else {
            // mapped ascending = reversed s, mapped = (x - hi, x - lo); suffix with hi >= x - thi
            let a = first_hi_ge(s, x - thi);
            for q in (a..k).rev() {
                d[n] = Interval { lo: x - s[q].hi, hi: x - s[q].lo };
                n += 1;
            }
            if k > a && d[n - 1].hi > thi {
                d[n - 1].hi = thi;
            }
        }
        left = n;
        let i = first_hi_ge(s, y);
        if i < k {
            d[n..n + k - i].copy_from_slice(&s[i..]);
            if d[n].lo < y {
                d[n].lo = y;
            }
            n += k - i;
        }
    } else {
        // left = skipped region (-inf, y]: originals; right = taken region [y+1, +inf): preimages
        let j = first_lo_gt(s, y);
        d[..j].copy_from_slice(&s[..j]);
        n = j;
        if j > 0 && d[n - 1].hi > y {
            d[n - 1].hi = y;
        }
        left = n;
        let tlo = y + 1;
        if !st.reflect {
            // suffix with mapped.hi >= tlo <=> hi >= tlo + x
            let i = first_hi_ge(s, tlo + x);
            let st0 = n;
            for q in i..k {
                d[n] = Interval { lo: s[q].lo - x, hi: s[q].hi - x };
                n += 1;
            }
            if n > st0 && d[st0].lo < tlo {
                d[st0].lo = tlo;
            }
        } else {
            // prefix with lo <= x - tlo, reversed
            let b = first_lo_gt(s, x - tlo);
            let st0 = n;
            for q in (0..b).rev() {
                d[n] = Interval { lo: x - s[q].hi, hi: x - s[q].lo };
                n += 1;
            }
            if n > st0 && d[st0].lo < tlo {
                d[st0].lo = tlo;
            }
        }
    }
    (n, left)
}

/// Runs the backward propagation; `f` receives the final sorted, disjoint intervals.
fn propagate<R>(input: &Input, target: i64, f: impl FnOnce(&[Interval]) -> R) -> R {
    SCRATCH.with(|cell| {
        let mut sc = cell.borrow_mut();
        let Scratch { a, b } = &mut *sc;
        if a.len() < 1 << 18 {
            a.resize(1 << 18, Interval { lo: 0, hi: 0 });
            b.resize(1 << 18, Interval { lo: 0, hi: 0 });
        }
        a[0] = Interval { lo: target, hi: target };
        let mut k = 1usize;
        for st in &input.backward {
            if b.len() < 2 * k + 4 {
                let need = 3 * k + 6;
                a.resize(need, Interval { lo: 0, hi: 0 });
                b.resize(need, Interval { lo: 0, hi: 0 });
            }
            if st.cond == 0 {
                if !st.reflect {
                    if st.a != 0 {
                        let (s, d) = (&a[..k], &mut b[..k]);
                        for i in 0..k {
                            d[i] = Interval { lo: s[i].lo + st.a, hi: s[i].hi + st.a };
                        }
                        std::mem::swap(a, b);
                    }
                } else {
                    let (s, d) = (&a[..k], &mut b[..k]);
                    for i in 0..k {
                        d[i] = Interval { lo: st.a - s[k - 1 - i].hi, hi: st.a - s[k - 1 - i].lo };
                    }
                    std::mem::swap(a, b);
                }
                continue;
            }
            let (mut n, left) = {
                let (s, d) = (&a[..k], &mut b[..]);
                conditional_step(s, d, st)
            };
            let d = &mut b[..];
            if left > 0 && left < n && d[left].lo <= d[left - 1].hi + 1 {
                d[left - 1].hi = d[left - 1].hi.max(d[left].hi);
                d.copy_within(left + 1..n, left);
                n -= 1;
            }
            k = n;
            std::mem::swap(a, b);
        }
        f(&a[..k])
    })
}

/// General fallback (the baseline algorithm) for inputs the fast parser rejects.
fn propagate_generic(prog: &[Instruction], target: i64) -> Vec<Interval> {
    let mut set = vec![Interval { lo: target, hi: target }];
    for ins in prog.iter().rev() {
        let inv = |iv: Interval| {
            if ins.reflect { Interval { lo: ins.x - iv.hi, hi: ins.x - iv.lo } } else { Interval { lo: iv.lo - ins.x, hi: iv.hi - ins.x } }
        };
        let mut next = Vec::with_capacity(2 * set.len());
        for &iv in &set {
            if ins.cond == 0 {
                next.push(inv(iv));
                continue;
            }
            let (taken, skipped) = if ins.cond == 1 {
                (Interval { lo: NEG_INF, hi: ins.y - 1 }, Interval { lo: ins.y, hi: POS_INF })
            } else {
                (Interval { lo: ins.y + 1, hi: POS_INF }, Interval { lo: NEG_INF, hi: ins.y })
            };
            let m = inv(iv);
            let (lo, hi) = (m.lo.max(taken.lo), m.hi.min(taken.hi));
            if lo <= hi {
                next.push(Interval { lo, hi });
            }
            let (lo, hi) = (iv.lo.max(skipped.lo), iv.hi.min(skipped.hi));
            if lo <= hi {
                next.push(Interval { lo, hi });
            }
        }
        next.sort_unstable_by_key(|iv| (iv.lo, iv.hi));
        set.clear();
        for iv in next {
            match set.last_mut() {
                Some(last) if iv.lo <= last.hi + 1 => last.hi = last.hi.max(iv.hi),
                _ => set.push(iv),
            }
        }
    }
    set
}

/// All inputs whose program output is `target`, as sorted disjoint intervals.
#[cfg_attr(not(test), allow(dead_code))]
pub fn preimages(input: &Input, target: i64) -> Vec<Interval> {
    if !input.ok {
        return propagate_generic(&input.program, target);
    }
    propagate(input, target, |s| s.to_vec())
}

/// Counts all integer location IDs that produce item number 2026.
pub fn part2(input: &Input) -> i64 {
    if !input.ok {
        return propagate_generic(&input.program, ITEM).iter().map(|iv| iv.hi - iv.lo + 1).sum();
    }
    propagate(input, ITEM, |s| s.iter().map(|iv| iv.hi - iv.lo + 1).sum())
}

#[cfg(test)]
mod tests {
    use super::*;

    const EXAMPLE: &str = "\
acc = acc + 48 if acc < 460
acc = 1538 - acc
acc = 2109 - acc if acc > 1055
acc = acc + 513
acc = acc + -8 if acc > 1554
acc = 3937 - acc
acc = 4773 - acc if acc > 2385
acc = acc + 1 if acc > 2380
acc = 4765 - acc if acc < 2382
acc = acc + -1 if acc < 2384
acc = 4769 - acc if acc < 2385
acc = acc + -359
";

    #[test]
    fn statement_snippets() {
        assert_eq!(run(&parse(b"acc = acc + -3"), 11), 8);
        assert_eq!(run(&parse(b"acc = 93 - acc"), 8), 85);
        assert_eq!(run(&parse(b"acc = acc + 10 if acc < 100"), 90), 100);
        assert_eq!(run(&parse(b"acc = acc + 10 if acc < 100"), 100), 100);
    }

    #[test]
    fn part1_example() {
        assert_eq!(part1(&parse(EXAMPLE.as_bytes())), 3545);
    }

    const LISTED: &str = "412, 415, 416, 421, 422, 423, 424, 429, 430, 433, 438, 441, 442, 447, \
448, 449, 450, 455, 456, 459, 460, 463, 464, 469, 470, 471, 472, 477, \
478, 481, 486, 489, 490, 495, 496, 497, 498, 503, 504, 507";

    #[test]
    fn part2_example() {
        let program = parse(EXAMPLE.as_bytes());
        assert_eq!(part2(&program), 40);
        let values: Vec<String> = preimages(&program, ITEM)
            .iter()
            .flat_map(|iv| (iv.lo..=iv.hi).map(|v| v.to_string()))
            .collect();
        assert_eq!(values.join(", "), LISTED.replace(" \\
", " "));
    }

    #[test]
    fn part2_example_brute_force() {
        let program = parse(EXAMPLE.as_bytes());
        let count = (-100_000..=100_000).filter(|&a| run(&program, a) == ITEM).count();
        assert_eq!(count, 40);
    }

    struct Rng(u64);
    impl Rng {
        fn next(&mut self) -> u64 {
            self.0 ^= self.0 << 13;
            self.0 ^= self.0 >> 7;
            self.0 ^= self.0 << 17;
            self.0
        }
        fn range(&mut self, s: i64) -> i64 {
            (self.next() % (2 * s as u64 + 1)) as i64 - s
        }
    }

    #[test]
    fn random_programs_match_brute_force_and_generic() {
        let mut rng = Rng(0x9e3779b97f4a7c15);
        for _ in 0..400 {
            let scale = [3i64, 7, 40, 3000][(rng.next() % 4) as usize];
            let n = 1 + rng.next() % 14;
            let mut text = String::new();
            for _ in 0..n {
                if rng.next() % 2 == 0 {
                    text += &format!("acc = acc + {}", rng.range(scale));
                } else {
                    text += &format!("acc = {} - acc", rng.range(scale));
                }
                if rng.next() % 3 != 0 {
                    let c = if rng.next() % 2 == 0 { '<' } else { '>' };
                    text += &format!(" if acc {c} {}", rng.range(scale));
                }
                text += "\n";
            }
            let input = parse(text.as_bytes());
            assert!(input.ok, "{text}");
            let fast = preimages(&input, ITEM);
            let generic = propagate_generic(&input.program, ITEM);
            assert_eq!(fast, generic, "{text}");
            let want = (-200_000..=200_000).filter(|&a| run(&input, a) == ITEM).count() as i64;
            assert_eq!(part2(&input), want, "{text}");
            for iv in &fast {
                assert_eq!(run(&input, iv.lo - 1) == ITEM, false, "{text}");
                assert_eq!(run(&input, iv.hi + 1) == ITEM, false, "{text}");
            }
        }
    }
}
