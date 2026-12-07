//! Day 4: the shortest printer program is the smallest period p whose residue classes have no colour conflict.

pub type Input = Vec<String>;

pub fn parse(text: &str) -> Input {
    text.split_ascii_whitespace().map(String::from).collect()
}

/// Every class `code[r], code[r+p], ...` may contain at most one distinct readable colour (`?` is a wildcard).
pub fn fits(code: &[u8], period: usize) -> bool {
    (0..period).all(|r| {
        let mut seen = None;
        code[r..].iter().step_by(period).filter(|&&c| c != b'?').all(|&c| *seen.get_or_insert(c) == c)
    })
}

pub fn min_period(code: &str) -> usize {
    let bytes = code.as_bytes();
    (1..bytes.len()).find(|&p| fits(bytes, p)).unwrap_or(bytes.len().max(1))
}

pub fn part1(codes: &Input) -> usize {
    codes.iter().map(|c| min_period(c)).sum()
}

pub fn part2(codes: &Input) -> usize {
    min_period(&codes.concat())
}

#[cfg(test)]
mod tests {
    use super::*;
    const EXAMPLE: &str = "rgbrgbrgbr\n?rv\no??v???y\n??bg?v??\n??b?????\n???\n";
    const EXAMPLE2: &str =
        "rro??\n?g\n?g???\n??r?????\n??g?\n??\nyy?v?o\n???v\nb?g??\n?y??v?or\n????r?o\n??\n?????\n?r??v?r\n";

    #[test]
    fn min_period_examples() {
        let got: Vec<usize> = parse(EXAMPLE).iter().map(|c| min_period(c)).collect();
        assert_eq!(got, [3, 2, 5, 4, 1, 1]);
    }

    #[test]
    fn part_examples() {
        assert_eq!(part1(&parse(EXAMPLE)), 16);
        assert_eq!(part2(&parse(EXAMPLE2)), 16);
    }
}
