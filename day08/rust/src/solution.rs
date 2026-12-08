//! Day 8 solution: every appended letter is a copy of an earlier one, so a letter at any position is found by
//! following the copies back into the seed instead of building the (huge) string.

use std::str::FromStr;

/// The seed letters and the 1-based position / length of the password inside the extended string.
#[derive(Debug, PartialEq, Eq)]
pub struct Input {
    pub seed: Vec<u8>,
    pub start: u64,
    pub length: u64,
}

impl FromStr for Input {
    type Err = String;

    /// Lines `Seed: abcde`, `Password start: 60`, `Password length: 8` (any order).
    fn from_str(text: &str) -> Result<Self, Self::Err> {
        let (mut seed, mut start, mut length) = (None, None, None);
        for (key, value) in text.lines().filter_map(|l| l.split_once(':')) {
            let value = value.trim();
            let number = || value.parse::<u64>().map_err(|e| format!("{key}: {e}"));
            match key.trim() {
                "Seed" => seed = Some(value.as_bytes().to_vec()),
                "Password start" => start = Some(number()?),
                "Password length" => length = Some(number()?),
                other => return Err(format!("unknown field {other}")),
            }
        }
        Ok(Input {
            seed: seed.ok_or("missing seed")?,
            start: start.ok_or("missing start")?,
            length: length.ok_or("missing length")?,
        })
    }
}

pub fn parse(text: &str) -> Input {
    text.parse().expect("valid input")
}

pub fn part1(input: &Input) -> String {
    password(&input.seed, input.start, input.length)
}

/// Part 2 moves the password start forward by 10^14 letters.
pub const PART2_OFFSET: u64 = 100_000_000_000_000;

pub fn part2(input: &Input) -> String {
    password(&input.seed, input.start + PART2_OFFSET, input.length)
}

/// The `length` letters starting at 1-based `start`.
pub fn password(seed: &[u8], start: u64, length: u64) -> String {
    (start..start + length).map(|p| letter_at(seed, p) as char).collect()
}

/// Triangular number 1 + 2 + … + k: how many letters steps 1..k have appended.
fn triangle(k: u64) -> u64 {
    k * (k + 1) / 2
}

/// Smallest k with triangle(k) >= n (floating-point estimate, corrected exactly).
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

/// Letter at 1-based `position`: step k writes positions k..2k−1 in reverse, so follow the copies back.
pub fn letter_at(seed: &[u8], position: u64) -> u8 {
    let seed_len = seed.len() as u64;
    let mut p = position;
    while p > seed_len {
        let n = p - seed_len; // index among all appended letters (1-based)
        let k = step(n); // the step that appended it
        let j = n - triangle(k - 1) - 1; // offset inside step k's block (0-based)
        p = 2 * k - 1 - j;
    }
    seed[(p - 1) as usize]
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

    const EXAMPLE: &str = "Seed: abcde\nPassword start: 60\nPassword length: 8\n";

    #[test]
    fn parses_example() {
        assert_eq!(parse(EXAMPLE), Input { seed: b"abcde".to_vec(), start: 60, length: 8 });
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
    }
}
