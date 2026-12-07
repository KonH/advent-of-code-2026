//! Day __D__ solution. TODO: describe the approach.

/// The parsed puzzle input.
pub type Input = Vec<String>;

pub fn parse(text: &str) -> Input {
    text.lines().map(str::trim).filter(|l| !l.is_empty()).map(String::from).collect()
}

pub fn part1(_input: &Input) -> i64 {
    0
}

pub fn part2(_input: &Input) -> i64 {
    0
}

#[cfg(test)]
mod tests {
    // TODO: puzzle examples, e.g.
    // #[test] fn example() { assert_eq!(super::part1(&super::parse("...")), 0); }
}
