//! Day 1: count every ID in a `HashMap`, rank the distinct IDs by count, multiply the first three.
use std::cmp::Reverse;
use std::collections::HashMap;

pub type Input = Vec<i64>;

pub fn parse(text: &str) -> Input {
    text.split_ascii_whitespace().map(|t| t.parse().expect("integer ID")).collect()
}

fn product_of_three(ids: &[i64], most_common: bool) -> i64 {
    let mut counts: HashMap<i64, usize> = HashMap::new();
    for &id in ids {
        *counts.entry(id).or_default() += 1;
    }
    let mut ranked: Vec<(i64, usize)> = counts.into_iter().collect();
    if most_common {
        ranked.sort_unstable_by_key(|&(id, n)| (Reverse(n), id)); // ties: smaller ID first
    } else {
        ranked.sort_unstable_by_key(|&(id, n)| (n, id));
    }
    ranked.iter().take(3).map(|&(id, _)| id).product()
}

pub fn part1(ids: &Input) -> i64 {
    product_of_three(ids, true)
}

pub fn part2(ids: &Input) -> i64 {
    product_of_three(ids, false)
}

#[cfg(test)]
mod tests {
    use super::*;
    const EXAMPLE: &str = "57 57 55 57 76 78 57 45 43 78 43 76 43 78 57 45 57 76 43 43 76";

    #[test]
    fn part1_example() {
        assert_eq!(part1(&parse(EXAMPLE)), 186276);
    }

    #[test]
    fn part2_example() {
        assert_eq!(part2(&parse(EXAMPLE)), 193050);
    }
}
