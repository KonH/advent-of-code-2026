//! Day 5 (optimized set).
//! * Every button is pre-digested at parse time into integer arithmetic: append = v * 10^k + A, division by a
//!   constant = multiply-shift with a magic number, octal = digit extraction with shifts, digit replacement =
//!   v + (to - from) * (sum of 10^i over the positions holding `from`). No strings.
//! * Part 1 (depth 3, at most 820 values): a small open-addressing hash set on the stack.
//! * Part 2 (four-digit screen): layered BFS over the 10 000 values; each button is applied to a whole layer in one
//!   tight (auto-vectorised) loop, and results are inserted branch-free through a byte "seen" table whose extra
//!   slot 10000 (refused presses) is permanently set: order[n] = w; n += !seen[w]; seen[w] = 1.

const LIMIT: u64 = 9999;
const REFUSED: u32 = LIMIT as u32 + 1;

#[derive(Clone, Debug)]
pub enum Button {
    Append { a: u64, scale: u64 },
    Multiply(u64),
    Divide { a: u64, magic: u64 }, // magic = ceil(2^40 / a): exact for v < 2^24
    Replace { from: u32, to: u32 },
    ReplaceString { from: String, to: String },
    Octal,
    Backspace,
}

pub type Input = Vec<Button>;

fn parse_button(s: &str) -> Button {
    match s {
        "oct" => Button::Octal,
        "bksp" => Button::Backspace,
        _ if s.starts_with('*') => Button::Multiply(s[1..].parse().unwrap()),
        _ if s.starts_with('/') => {
            let a: u64 = s[1..].parse().unwrap();
            assert!(a > 0, "division by zero");
            Button::Divide { a, magic: ((1u64 << 40) + a - 1) / a }
        }
        _ => match s.split_once("->") {
            Some((f, t)) if f.len() == 1 && t.len() == 1 => {
                Button::Replace { from: (f.as_bytes()[0] - b'0') as u32, to: (t.as_bytes()[0] - b'0') as u32 }
            }
            Some((f, t)) => Button::ReplaceString { from: f.to_string(), to: t.to_string() },
            None => Button::Append { a: s.parse().unwrap(), scale: 10u64.pow(s.len() as u32) },
        },
    }
}

pub fn parse(data: &[u8]) -> Input {
    let text = std::str::from_utf8(data).expect("ASCII input");
    text.split('[').skip(1).map(|t| parse_button(&t[..t.find(']').expect("unclosed button")])).collect()
}

fn octal_digits(mut v: u64) -> u64 {
    let (mut r, mut place) = (0, 1);
    while v > 0 {
        r += (v & 7) * place;
        v >>= 3;
        place *= 10;
    }
    r
}

/// General press (any non-negative value).
pub fn press(b: &Button, v: u64) -> u64 {
    match *b {
        Button::Append { a, scale } => if v == 0 { a } else { v * scale + a },
        Button::Multiply(a) => v * a,
        Button::Divide { a, .. } => v / a,
        Button::Replace { from, to } => {
            if v == 0 {
                return if from == 0 { to as u64 } else { 0 };
            }
            let (mut delta, mut place, mut x) = (0i64, 1i64, v);
            while x > 0 {
                if (x % 10) as u32 == from {
                    delta += place;
                }
                x /= 10;
                place *= 10;
            }
            (v as i64 + (to as i64 - from as i64) * delta) as u64
        }
        Button::ReplaceString { ref from, ref to } => v.to_string().replace(from.as_str(), to).parse().unwrap_or(0),
        Button::Octal => octal_digits(v),
        Button::Backspace => v / 10,
    }
}

/// Small open-addressing set (part 1 has at most 820 values).
struct SmallSet {
    slot: [u64; 4096],
    sum: u64,
    len: usize,
}

impl SmallSet {
    const EMPTY: u64 = u64::MAX;
    fn new() -> Self {
        SmallSet { slot: [Self::EMPTY; 4096], sum: 0, len: 0 }
    }
    fn insert(&mut self, v: u64) -> bool {
        let mut h = (v.wrapping_mul(0x9E37_79B9_7F4A_7C15) >> 52) as usize;
        loop {
            match self.slot[h] {
                Self::EMPTY => break,
                x if x == v => return false,
                _ => h = (h + 1) & 4095,
            }
        }
        self.slot[h] = v;
        self.sum += v;
        self.len += 1;
        true
    }
}

fn depth_search(buttons: &Input, presses: usize) -> SmallSet {
    let mut set = SmallSet::new();
    set.insert(0);
    let (mut frontier, mut next) = (vec![0u64], Vec::with_capacity(1024));
    for _ in 0..presses {
        next.clear();
        for &v in &frontier {
            for b in buttons {
                let w = press(b, v);
                if set.insert(w) {
                    next.push(w);
                }
            }
        }
        std::mem::swap(&mut frontier, &mut next);
    }
    set
}

#[allow(dead_code)] // used by the tests
pub fn reachable_count(buttons: &Input, presses: usize) -> usize {
    depth_search(buttons, presses).len
}

pub fn part1(buttons: &Input) -> i64 {
    depth_search(buttons, 3).sum as i64
}

#[inline(always)]
fn clamp(w: u64) -> u32 {
    if w > LIMIT { REFUSED } else { w as u32 }
}

/// One button applied to a whole layer; the operation is fixed per loop so each loop vectorises.
fn apply_layer(b: &Button, layer: &[u32], out: &mut [u32]) {
    let out = &mut out[..layer.len()];
    match *b {
        Button::Append { a, scale } => {
            for (o, &v) in out.iter_mut().zip(layer) {
                *o = clamp(if v == 0 { a } else { v as u64 * scale + a });
            }
        }
        Button::Multiply(a) => out.iter_mut().zip(layer).for_each(|(o, &v)| *o = clamp(v as u64 * a)),
        Button::Divide { magic, .. } => out.iter_mut().zip(layer).for_each(|(o, &v)| *o = ((v as u64 * magic) >> 40) as u32),
        Button::Backspace => out.iter_mut().zip(layer).for_each(|(o, &v)| *o = v / 10),
        Button::Octal => out.iter_mut().zip(layer).for_each(|(o, &v)| {
            *o = clamp(((v & 7) + 10 * (v >> 3 & 7) + 100 * (v >> 6 & 7) + 1000 * (v >> 9 & 7) + 10000 * (v >> 12 & 7)) as u64)
        }),
        Button::Replace { from, to } => {
            let diff = to as i64 - from as i64;
            for (o, &v) in out.iter_mut().zip(layer) {
                let (d0, d1, d2, d3) = (v % 10, v / 10 % 10, v / 100 % 10, v / 1000);
                let delta = (d0 == from) as i64
                    + 10 * (v >= 10 && d1 == from) as i64
                    + 100 * (v >= 100 && d2 == from) as i64
                    + 1000 * (v >= 1000 && d3 == from) as i64;
                *o = clamp((v as i64 + diff * delta) as u64);
            }
        }
        _ => out.iter_mut().zip(layer).for_each(|(o, &v)| *o = clamp(press(b, v as u64))),
    }
}

pub fn part2(buttons: &Input) -> i64 {
    let mut seen = [0u8; REFUSED as usize + 1];
    let mut order = [0u32; REFUSED as usize + 1];
    let mut results = [0u32; REFUSED as usize + 1];
    seen[0] = 1;
    seen[REFUSED as usize] = 1;
    let (mut start, mut end, mut tail) = (0usize, 1usize, 1usize);
    while start < end {
        let n = end - start;
        for b in buttons {
            let (done, _) = order.split_at(end);
            apply_layer(b, &done[start..], &mut results);
            for &c in &results[..n] {
                // SAFETY-free: c <= 10000 by construction (clamp), tail <= 10000 (each value enters once)
                order[tail] = c;
                tail += (seen[c as usize] ^ 1) as usize;
                seen[c as usize] = 1;
            }
        }
        start = end;
        end = tail;
    }
    order[..tail].iter().map(|&v| v as i64).sum()
}

#[cfg(test)]
mod tests {
    use super::*;
    const EXAMPLE: &str = "[9] [*9] [/2] [1->9] [oct] [bksp]\n";

    fn one(s: &str) -> Button {
        parse(s.as_bytes()).remove(0)
    }

    #[test]
    fn buttons() {
        for (b, v, want) in [
            ("[3]", 0, 3), ("[3]", 3, 33), ("[*11]", 123, 1353), ("[/7]", 118, 16), ("[1->8]", 101, 808),
            ("[0->8]", 0, 8), ("[oct]", 123, 173), ("[bksp]", 26, 2), ("[1->0]", 10, 0), ("[12->3]", 1212, 33),
        ] {
            assert_eq!(press(&one(b), v), want, "{b} on {v}");
        }
    }

    #[test]
    fn examples() {
        assert_eq!(reachable_count(&parse(EXAMPLE.as_bytes()), 3), 22);
        assert_eq!(part1(&parse(EXAMPLE.as_bytes())), 4268);
        assert_eq!(part2(&parse(EXAMPLE.as_bytes())), 35332647);
    }

    #[test]
    fn layer_ops_match_general_press() {
        let buttons = parse(b"[7] [*3] [/7] [3->5] [0->9] [oct] [bksp] [12]");
        let layer: Vec<u32> = (0..10000).collect();
        let mut out = vec![0u32; 10001];
        for b in &buttons {
            apply_layer(b, &layer, &mut out);
            for (&v, &o) in layer.iter().zip(&out) {
                assert_eq!(o, clamp(press(b, v as u64)), "{b:?} on {v}");
            }
        }
    }
}
