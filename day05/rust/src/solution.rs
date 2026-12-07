//! Day 5: a breadth-first search over displayed values; every button is a function value -> value.
use std::collections::HashSet;

pub const SCREEN_LIMIT: i64 = 9999;

#[derive(Clone, Debug)]
pub enum Button {
    Append { a: i64, scale: i64 },
    Multiply(i64),
    Divide(i64),
    Replace { from: String, to: String },
    Octal,
    Backspace,
}

impl Button {
    pub fn press(&self, v: i64) -> i64 {
        match self {
            Button::Append { a, .. } if v == 0 => *a,
            Button::Append { a, scale } => v * scale + a,
            Button::Multiply(a) => v * a,
            Button::Divide(a) => v / a,
            Button::Replace { from, to } => v.to_string().replace(from.as_str(), to).parse().unwrap_or(0),
            Button::Octal => format!("{v:o}").parse().expect("octal digits"),
            Button::Backspace => v / 10,
        }
    }
}

impl std::str::FromStr for Button {
    type Err = std::num::ParseIntError;
    fn from_str(s: &str) -> Result<Self, Self::Err> {
        Ok(match s {
            "oct" => Button::Octal,
            "bksp" => Button::Backspace,
            _ if s.starts_with('*') => Button::Multiply(s[1..].parse()?),
            _ if s.starts_with('/') => Button::Divide(s[1..].parse()?),
            _ => match s.split_once("->") {
                Some((from, to)) => Button::Replace { from: from.into(), to: to.into() },
                None => Button::Append { a: s.parse()?, scale: 10i64.pow(s.len() as u32) },
            },
        })
    }
}

pub type Input = Vec<Button>;

/// Buttons are written like "[6] [*8] [/3] [1->9] [oct] [bksp]".
pub fn parse(text: &str) -> Input {
    text.split('[').skip(1).map(|s| s.split(']').next().unwrap().parse().expect("button")).collect()
}

/// Values reachable with at most `presses` presses (layered BFS; a value is expanded once, at its first layer).
pub fn reachable(buttons: &[Button], presses: usize) -> HashSet<i64> {
    let mut seen = HashSet::from([0]);
    let mut frontier = vec![0];
    for _ in 0..presses {
        let mut next = Vec::new();
        for &v in &frontier {
            for b in buttons {
                let w = b.press(v);
                if seen.insert(w) {
                    next.push(w);
                }
            }
        }
        frontier = next;
    }
    seen
}

/// Values the four-digit screen can show after any number of presses (graph search over 0..=9999).
pub fn reachable_on_screen(buttons: &[Button]) -> Vec<bool> {
    let mut seen = vec![false; SCREEN_LIMIT as usize + 1];
    seen[0] = true;
    let mut stack = vec![0i64];
    while let Some(v) = stack.pop() {
        for b in buttons {
            let w = b.press(v);
            if w <= SCREEN_LIMIT && !seen[w as usize] {
                seen[w as usize] = true;
                stack.push(w);
            }
        }
    }
    seen
}

pub fn part1(buttons: &Input) -> i64 {
    reachable(buttons, 3).iter().sum()
}

pub fn part2(buttons: &Input) -> i64 {
    reachable_on_screen(buttons).iter().enumerate().filter(|&(_, &ok)| ok).map(|(v, _)| v as i64).sum()
}

#[cfg(test)]
mod tests {
    use super::*;
    const EXAMPLE: &str = "[9] [*9] [/2] [1->9] [oct] [bksp]\n";

    #[test]
    fn part1_example() {
        assert_eq!(reachable(&parse(EXAMPLE), 3).len(), 22);
        assert_eq!(part1(&parse(EXAMPLE)), 4268);
    }

    #[test]
    fn part2_example() {
        assert_eq!(part2(&parse(EXAMPLE)), 35332647);
    }
}
