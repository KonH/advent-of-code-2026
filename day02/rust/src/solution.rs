//! Day 2: colours are indexes into the cycle "roygbv"; part 2 only needs how many of each colour there are.
const PALETTE: &[u8; 6] = b"roygbv";
const N: usize = PALETTE.len();

pub type Input = Vec<usize>;

pub fn parse(text: &str) -> Input {
    text.trim()
        .bytes()
        .map(|c| PALETTE.iter().position(|&p| p == c).unwrap_or_else(|| panic!("unknown colour {:?}", c as char)))
        .collect()
}

/// Distance to the next waypoint of colour `to` (a full lap when it is the current colour).
fn step(from: usize, to: usize) -> i64 {
    match (to + N - from) % N {
        0 => N as i64,
        d => d as i64,
    }
}

pub fn part1(program: &Input) -> i64 {
    program
        .iter()
        .fold((0, 0), |(total, pos), &c| (total + step(pos, c), c))
        .0
}

pub fn part2(program: &Input) -> i64 {
    let mut counts = [0i64; N];
    for &c in program {
        counts[c] += 1;
    }
    let (mut total, mut pos) = (0, 0);
    loop {
        total += N as i64 * std::mem::take(&mut counts[pos]); // all remaining instructions of this colour: full laps
        let Some(next) = (1..N).map(|k| (pos + N - k) % N).find(|&c| counts[c] > 0) else {
            return total;
        };
        total += step(pos, next);
        counts[next] -= 1;
        pos = next;
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn part1_examples() {
        for (p, want) in [("obbvb", 16), ("roygbv", 11), ("vbgyor", 30), ("vvvvvv", 35)] {
            assert_eq!(part1(&parse(p)), want, "{p}");
        }
    }

    #[test]
    fn part2_examples() {
        for (p, want) in [("rybryb", 32), ("vrvbvg", 33), ("groovyyoyo", 55), ("roygbvroygbvroygbv", 103)] {
            assert_eq!(part2(&parse(p)), want, "{p}");
        }
    }
}
