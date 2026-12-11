//! Day 11: Sprawling Warehouse. The input is a straight-line program for a one-register machine.
//!
//! Part 1: run the program once with acc = 2026 and report the final accumulator.

/// Optional condition attached to an instruction.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Cond {
    Always,
    Less,
    Greater,
}

/// One instruction: `acc = acc + X` or `acc = X - acc`, run only if the condition holds.
#[derive(Debug, Clone, Copy)]
pub struct Instruction {
    pub x: i64,
    pub y: i64,
    pub reflect: bool,
    pub cond: Cond,
}

impl Instruction {
    fn applies(self, acc: i64) -> bool {
        match self.cond {
            Cond::Always => true,
            Cond::Less => acc < self.y,
            Cond::Greater => acc > self.y,
        }
    }

    fn apply(self, acc: i64) -> i64 {
        if self.reflect { self.x - acc } else { acc + self.x }
    }
}

/// The parsed program.
pub type Input = Vec<Instruction>;

pub const ITEM: i64 = 2026;
pub const NEG_INF: i64 = i64::MIN / 4;
pub const POS_INF: i64 = i64::MAX / 4;

/// Closed integer interval; `NEG_INF` / `POS_INF` stand for unbounded ends.
pub type Interval = (i64, i64);

fn intersect((a_lo, a_hi): Interval, (b_lo, b_hi): Interval) -> Option<Interval> {
    let (lo, hi) = (a_lo.max(b_lo), a_hi.min(b_hi));
    (lo <= hi).then_some((lo, hi))
}

/// Maps an interval through the instruction's operation; `inverse` selects a - X instead of a + X.
fn map_through(ins: &Instruction, (lo, hi): Interval, inverse: bool) -> Interval {
    if ins.reflect {
        (ins.x - hi, ins.x - lo)
    } else {
        let d = if inverse { -ins.x } else { ins.x };
        (lo + d, hi + d)
    }
}

/// Sorts intervals and merges overlapping or adjacent ones.
fn normalize(v: &mut Vec<Interval>) {
    v.sort_unstable();
    let mut n = 0;
    for i in 0..v.len() {
        let (lo, hi) = v[i];
        if n > 0 && lo <= v[n - 1].1 + 1 {
            v[n - 1].1 = v[n - 1].1.max(hi);
        } else {
            v[n] = (lo, hi);
            n += 1;
        }
    }
    v.truncate(n);
}

fn num(s: &str) -> i64 {
    s.parse().expect("integer")
}

pub fn parse(text: &str) -> Input {
    text.lines()
        .map(str::trim)
        .filter(|l| !l.is_empty())
        .map(|line| {
            // acc = acc + X [if acc < Y]   or   acc = X - acc [if acc < Y]
            let t: Vec<&str> = line.split_whitespace().collect();
            let reflect = t[2] != "acc";
            let x = num(if reflect { t[2] } else { t[4] });
            let (cond, y) = if t.len() > 5 {
                let cond = if t[t.len() - 2] == "<" { Cond::Less } else { Cond::Greater };
                (cond, num(t[t.len() - 1]))
            } else {
                (Cond::Always, 0)
            };
            Instruction { x, y, reflect, cond }
        })
        .collect()
}

/// Runs the whole program on one starting accumulator value.
pub fn run(program: &[Instruction], acc: i64) -> i64 {
    program.iter().fold(acc, |acc, ins| if ins.applies(acc) { ins.apply(acc) } else { acc })
}

pub fn part1(input: &Input) -> i64 {
    run(input, ITEM)
}

/// All inputs whose program output is `target`, as sorted disjoint intervals.
pub fn preimages(program: &[Instruction], target: i64) -> Vec<Interval> {
    let mut set = vec![(target, target)];
    let mut next = Vec::new();
    for ins in program.iter().rev() {
        next.clear();
        let (taken, skipped) = match ins.cond {
            Cond::Less => ((NEG_INF, ins.y - 1), (ins.y, POS_INF)),
            _ => ((ins.y + 1, POS_INF), (NEG_INF, ins.y)),
        };
        for &iv in &set {
            if ins.cond == Cond::Always {
                next.push(map_through(ins, iv, true));
                continue;
            }
            next.extend(intersect(map_through(ins, iv, true), taken));
            next.extend(intersect(iv, skipped));
        }
        normalize(&mut next);
        std::mem::swap(&mut set, &mut next);
    }
    set
}

/// Counts all integer location IDs that produce item number 2026.
pub fn part2(input: &Input) -> i64 {
    preimages(input, ITEM).iter().map(|&(lo, hi)| hi - lo + 1).sum()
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
        assert_eq!(run(&parse("acc = acc + -3"), 11), 8);
        assert_eq!(run(&parse("acc = 93 - acc"), 8), 85);
        assert_eq!(run(&parse("acc = acc + 10 if acc < 100"), 90), 100);
        assert_eq!(run(&parse("acc = acc + 10 if acc < 100"), 100), 100);
    }

    #[test]
    fn part1_example() {
        assert_eq!(part1(&parse(EXAMPLE)), 3545);
    }

    const LISTED: &str = "412, 415, 416, 421, 422, 423, 424, 429, 430, 433, 438, 441, 442, 447, \
448, 449, 450, 455, 456, 459, 460, 463, 464, 469, 470, 471, 472, 477, \
478, 481, 486, 489, 490, 495, 496, 497, 498, 503, 504, 507";

    #[test]
    fn part2_example() {
        let program = parse(EXAMPLE);
        assert_eq!(part2(&program), 40);
        let values: Vec<String> = preimages(&program, ITEM)
            .iter()
            .flat_map(|&(lo, hi)| (lo..=hi).map(|v| v.to_string()))
            .collect();
        assert_eq!(values.join(", "), LISTED.replace(" \\
", " "));
    }

    #[test]
    fn part2_example_brute_force() {
        let program = parse(EXAMPLE);
        let count = (-100_000..=100_000).filter(|&a| run(&program, a) == ITEM).count();
        assert_eq!(count, 40);
    }
}
