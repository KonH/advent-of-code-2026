//! Day 3: every map row is a bit set of `u64` words; a square is counted once by its edge vector (dx, dy) with
//! dx >= 1, dy >= 0, and for a base row the four shifted corner rows are ANDed 64 columns at a time.

pub struct Forest {
    rows: Vec<Vec<u64>>,
    width: usize,
}

pub type Input = Forest;

pub fn parse(text: &str) -> Input {
    let lines: Vec<&str> = text.split_ascii_whitespace().collect();
    let width = lines.iter().map(|l| l.len()).max().unwrap_or(0);
    let rows = lines
        .iter()
        .map(|line| {
            let mut row = vec![0u64; line.len().div_ceil(64)];
            for (c, _) in line.bytes().enumerate().filter(|&(_, b)| b == b'#') {
                row[c / 64] |= 1 << (c % 64);
            }
            row
        })
        .collect();
    Forest { rows, width }
}

/// 64 bits of `row` starting at column 64*w + k (k may be negative), zeros outside the row.
fn window(row: &[u64], w: usize, k: isize) -> u64 {
    let start = 64 * w as isize + k;
    let (q, b) = (start.div_euclid(64), start.rem_euclid(64) as u32);
    let word = |i: isize| if i < 0 { 0 } else { row.get(i as usize).copied().unwrap_or(0) };
    let lo = word(q) >> b;
    if b == 0 { lo } else { lo | word(q + 1) << (64 - b) }
}

fn squares(f: &Forest, dx: usize, dy: usize) -> i64 {
    let rows = &f.rows;
    (0..rows.len().saturating_sub(dx + dy))
        .map(|r| {
            let (a, b, c, d) = (&rows[r], &rows[r + dy], &rows[r + dx + dy], &rows[r + dx]);
            (0..a.len())
                .map(|w| {
                    let bits = a[w]
                        & window(b, w, dx as isize)
                        & window(c, w, dx as isize - dy as isize)
                        & window(d, w, -(dy as isize));
                    bits.count_ones() as i64
                })
                .sum::<i64>()
        })
        .sum()
}

pub fn part1(f: &Input) -> i64 {
    (1..f.rows.len().min(f.width)).map(|s| squares(f, s, 0)).sum()
}

pub fn part2(f: &Input) -> i64 {
    let limit = f.rows.len().min(f.width).saturating_sub(1);
    (1..=limit).flat_map(|dx| (0..=limit - dx).map(move |dy| (dx, dy))).map(|(dx, dy)| squares(f, dx, dy)).sum()
}

#[cfg(test)]
mod tests {
    use super::*;
    fn grid(s: &str) -> Forest {
        parse(&s.replace('/', "\n"))
    }

    #[test]
    fn part1_examples() {
        for (m, want) in [
            ("#...#/...../...../...../#...#", 1), (".#..#/...../...../.#..#/.....", 1),
            ("#..#/.##./.##./#..#", 2), ("#...#../......./..#...#/......./#...#../......./..#...#", 2),
            ("#.#.#/...../#.#.#/...../#.#.#", 5), ("#####/#####/#####/#####/#####", 30),
        ] {
            assert_eq!(part1(&grid(m)), want, "{m}");
        }
    }

    #[test]
    fn part2_examples() {
        for (m, want) in [
            (".#.../....#/...../#..../...#.", 1), ("....#../......./#....../......./......#/......./..#....", 1),
            ("#..#..#/......./......./#..#..#/......./......./#..#..#", 6),
            ("..#..../....#../.#....#/...#.../#....#./..#..../....#..", 6),
            ("#.###/.##.#/##.##/.#.#./.##.#", 5), ("#######/#######/#######/#######/#######/#######/#######", 196),
        ] {
            assert_eq!(part2(&grid(m)), want, "{m}");
        }
    }
}
