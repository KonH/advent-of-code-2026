//! Day 8 solution (optimized set). The baseline follows the copies back letter by letter (16 letters x 3-6 hops,
//! each hop with a square root). A *run* of consecutive positions inside one step's block is a copy of a run of
//! consecutive source positions read backwards, so the whole password range is mapped at once: split it at block
//! boundaries, map each piece to its reversed source range and recurse until the range lies inside a short prefix
//! of the extended string (the seed grown to <= 64 letters on the stack), where it is copied.

/// The seed letters (inline when short, so parsing allocates nothing) and the password's 1-based start / length.
#[derive(Debug, PartialEq, Eq)]
pub struct Input {
    inline: [u8; 32],
    inline_len: usize,
    heap: Vec<u8>,
    pub start: u64,
    pub length: u64,
}

impl Input {
    pub fn seed(&self) -> &[u8] {
        if self.heap.is_empty() { &self.inline[..self.inline_len] } else { &self.heap }
    }
}

fn number(v: &[u8]) -> u64 {
    assert!(!v.is_empty(), "bad number");
    v.iter().fold(0u64, |acc, &c| {
        assert!(c.is_ascii_digit(), "bad number");
        acc * 10 + u64::from(c - b'0')
    })
}

fn trim(mut v: &[u8]) -> &[u8] {
    while let [b' ' | b'\r', rest @ ..] = v {
        v = rest;
    }
    while let [rest @ .., b' ' | b'\r'] = v {
        v = rest;
    }
    v
}

/// Lines `Seed: abcde`, `Password start: 60`, `Password length: 8` (any order).
pub fn parse(data: &[u8]) -> Input {
    let mut input = Input { inline: [0; 32], inline_len: 0, heap: Vec::new(), start: 0, length: 0 };
    for line in data.split(|&c| c == b'\n') {
        let Some(colon) = line.iter().position(|&c| c == b':') else { continue };
        let (key, value) = (&line[..colon], trim(&line[colon + 1..]));
        match key {
            b"Seed" => {
                assert!(value.iter().all(u8::is_ascii_lowercase), "seed must be lowercase letters");
                if value.len() <= 32 {
                    input.inline[..value.len()].copy_from_slice(value);
                    input.inline_len = value.len();
                } else {
                    input.heap = value.to_vec();
                }
            }
            b"Password start" => input.start = number(value),
            b"Password length" => input.length = number(value),
            _ => panic!("unknown field"),
        }
    }
    assert!(input.seed().len() >= 2 && input.start >= 1, "bad input");
    input
}

pub fn part1(input: &Input) -> String {
    password(input.seed(), input.start, input.length)
}

/// Part 2 moves the password start forward by 10^14 letters.
pub const PART2_OFFSET: u64 = 100_000_000_000_000;

pub fn part2(input: &Input) -> String {
    password(input.seed(), input.start + PART2_OFFSET, input.length)
}

#[inline(always)]
fn triangle(k: u64) -> u64 {
    k * (k + 1) / 2
}

/// Smallest k with triangle(k) >= n (n >= 1).
#[inline(always)]
fn step(n: u64) -> u64 {
    let mut k = (2.0 * n as f64).sqrt() as u64;
    while triangle(k) < n {
        k += 1;
    }
    while k > 1 && triangle(k - 1) >= n {
        k -= 1;
    }
    k
}

/// Writes the letters of positions p .. p+len-1 to out[at], out[at+dir], ... `grown` is a prefix of the
/// extended string (at least the seed) and `seed_len` the original seed length used by the block formula.
fn fill(grown: &[u8], seed_len: u64, mut p: u64, mut len: u64, out: &mut [u8], mut at: isize, dir: isize) {
    let size = grown.len() as u64;
    while len > 0 {
        if p <= size {
            let m = len.min(size - p + 1);
            for i in 0..m {
                out[(at + i as isize * dir) as usize] = grown[(p - 1 + i) as usize];
            }
            p += m;
            len -= m;
            at += m as isize * dir;
            continue;
        }
        let n = p - seed_len; // n-th appended letter
        let k = step(n);
        let m = len.min(triangle(k) - n + 1); // letters left in step k's block
        let src = 2 * k - 1 - (n - triangle(k - 1) - 1); // source of the first one; the rest descend
        fill(grown, seed_len, src - m + 1, m, out, at + (m as isize - 1) * dir, -dir);
        p += m;
        len -= m;
        at += m as isize * dir;
    }
}

/// The `length` letters starting at 1-based `start` of the extended string.
pub fn password(seed: &[u8], start: u64, length: u64) -> String {
    let mut out = vec![b'?'; length as usize];
    let seed_len = seed.len() as u64;
    if seed.len() > 256 {
        fill(seed, seed_len, start, length, &mut out, 0, 1);
    } else {
        // grow the seed by whole steps while it stays <= 64 letters
        let mut pre = [0u8; 256];
        pre[..seed.len()].copy_from_slice(seed);
        let (mut size, mut k) = (seed.len(), 1usize);
        while size + k <= 64 {
            for j in 0..k {
                pre[size + j] = pre[2 * k - 2 - j];
            }
            size += k;
            k += 1;
        }
        fill(&pre[..size], seed_len, start, length, &mut out, 0, 1);
    }
    // SAFETY: every byte is copied from the seed, which parse() checked to be ASCII letters (the tests pass
    // ASCII seeds too), so the bytes are valid UTF-8 and from_utf8 would only add a validation pass.
    unsafe { String::from_utf8_unchecked(out) }
}

/// The extended string after `steps` steps (brute force, for the tests).
#[cfg(test)]
pub fn extend(seed: &str, steps: usize) -> String {
    let mut s = seed.as_bytes().to_vec();
    for n in 1..=steps {
        for i in (n..2 * n).rev() {
            s.push(s[i - 1]);
        }
    }
    String::from_utf8(s).expect("ascii")
}

#[cfg(test)]
mod tests {
    use super::*;

    const EXAMPLE: &[u8] = b"Seed: abcde\nPassword start: 60\nPassword length: 8\n";

    #[test]
    fn parses_example() {
        let input = parse(EXAMPLE);
        assert_eq!((input.seed(), input.start, input.length), (&b"abcde"[..], 60, 8));
    }

    #[test]
    fn extends_example() {
        assert_eq!(extend("abcde", 4), "abcdeacbedccaed");
        assert_eq!(
            extend("abcde", 11),
            "abcdeacbedccaedebcaecdebcaaccdebcdeaccdebbedeaccdeacbedeaccdceacbedeacc"
        );
    }

    #[test]
    fn part1_example() {
        assert_eq!(part1(&parse(EXAMPLE)), "dceacbed");
    }

    #[test]
    fn part2_example() {
        assert_eq!(part2(&parse(EXAMPLE)), "edebcaac");
    }

    #[test]
    fn lookup_matches_brute_force() {
        let built = extend("xyzzyq", 200);
        assert_eq!(password(b"xyzzyq", 1, built.len() as u64), built);
        let mut state = 8u64;
        let mut rnd = |m: u64| {
            state = state.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
            (state >> 33) % m
        };
        for _ in 0..300 {
            let seed: String = (0..2 + rnd(15)).map(|_| (b'a' + rnd(26) as u8) as char).collect();
            let full = extend(&seed, 120);
            let len = rnd(200);
            let start = 1 + rnd(full.len() as u64 - len);
            assert_eq!(password(seed.as_bytes(), start, len), full[(start - 1) as usize..(start - 1 + len) as usize]);
        }
        let long: String = (0..300).map(|_| (b'a' + rnd(26) as u8) as char).collect();
        let full = extend(&long, 60);
        for s in (1..full.len() as u64 - 40).step_by(37) {
            assert_eq!(password(long.as_bytes(), s, 40), full[(s - 1) as usize..(s + 39) as usize]);
        }
    }
}
