//! Day 3 (optimized set): fix one corner on a tree instead of sweeping every edge vector over every row.
//! A square with corner p = (x, y) and edge vector (dx, dy), dx >= 1, dy >= 0, has the other corners
//!   q  = (x + dx,      y + dy)       -> row y + dy at column x + dx
//!   c3 = (x + dx - dy, y + dx + dy)  -> diagonal col - row = x - y - 2dy (independent of dx!) at row y + dy + dx
//!   c4 = (x - dy,      y + dx)       -> column x - dy at row y + dx
//! so for a fixed tree and dy all dx are tested at once: the row, column and diagonal bit sets are read starting
//! just after the tree (bit dx - 1 <-> edge length dx), ANDed and counted. Windows are unaligned 64-bit loads
//! (56 usable bits each); two chunks are always evaluated so the hot loop has no data-dependent branches.

pub const MAX_SIDE: usize = 255;
const STRIDE: usize = 80; // bytes per bit set: 256 bits + room for a window that starts near the end

pub struct Input {
    width: usize,
    height: usize,
    rows: Vec<u8>,   // rows[r]: bit c = tree at (c, r)
    cols: Vec<u8>,   // cols[c]: bit r = tree at (c, r)
    diags: Vec<u8>,  // diags[c - r + height - 1]: bit r = tree at (c, r)
    trees: Vec<u16>, // (r << 8) | c
}

fn set_bit(set: &mut [u8], i: usize) {
    set[i >> 3] |= 1 << (i & 7);
}

/// Row bit mask of up to 64 cells.
fn row_mask(cells: &[u8]) -> u64 {
    #[cfg(target_feature = "avx512bw")]
    unsafe {
        use std::arch::x86_64::*;
        let lanes: __mmask64 = if cells.len() >= 64 { !0 } else { (1u64 << cells.len()) - 1 };
        let v = _mm512_maskz_loadu_epi8(lanes, cells.as_ptr() as *const i8);
        return _mm512_mask_cmpeq_epi8_mask(lanes, v, _mm512_set1_epi8(b'#' as i8));
    }
    #[allow(unreachable_code)]
    cells.iter().enumerate().fold(0u64, |m, (i, &b)| m | ((b == b'#') as u64) << i)
}

pub fn parse(data: &[u8]) -> Input {
    let lines: Vec<&[u8]> = data
        .split(|&b| b == b'\n')
        .map(|l| l.strip_suffix(b"\r").unwrap_or(l))
        .filter(|l| !l.is_empty())
        .collect();
    let height = lines.len();
    let width = lines.iter().map(|l| l.len()).max().unwrap_or(0);
    assert!(width <= MAX_SIDE && height <= MAX_SIDE, "map larger than {MAX_SIDE}");
    let mut rows = vec![0u8; height * STRIDE];
    let mut cols = vec![0u8; width * STRIDE];
    let mut diags = vec![0u8; (width + height) * STRIDE];
    let mut trees = Vec::with_capacity(2048);
    for (r, line) in lines.iter().enumerate() {
        for c0 in (0..line.len()).step_by(64) {
            let mut m = row_mask(&line[c0..line.len().min(c0 + 64)]);
            rows[r * STRIDE + c0 / 8..][..8].copy_from_slice(&m.to_le_bytes());
            while m != 0 {
                let c = c0 + m.trailing_zeros() as usize;
                m &= m - 1;
                trees.push((r << 8 | c) as u16);
                set_bit(&mut cols[c * STRIDE..], r);
                set_bit(&mut diags[(c + height - 1 - r) * STRIDE..], r);
            }
        }
    }
    Input { width, height, rows, cols, diags, trees }
}

/// Bits [bit, bit + 56) of a bit set. Safety: callers stay inside the padded set (every window ends before
/// STRIDE bytes; `count_run` callers pass sets that start at a multiple of STRIDE inside the vectors).
#[inline(always)]
fn window(set: *const u8, bit: usize) -> u64 {
    unsafe { u64::from_le(set.add(bit >> 3).cast::<u64>().read_unaligned()) >> (bit & 7) }
}

#[inline(always)]
fn low_bits(m: u64, n: usize) -> u64 {
    if n >= 64 { m } else { m & ((1u64 << n) - 1) }
}

/// Number of dx in [1, len] whose three remaining corners are trees (each window starts at the bit for dx = 1).
#[inline(always)]
fn count_run(a: *const u8, sa: usize, b: *const u8, sb: usize, c: *const u8, sc: usize, len: usize) -> u32 {
    let m0 = window(a, sa) & window(b, sb) & window(c, sc);
    let m1 = window(a, sa + 56) & window(b, sb + 56) & window(c, sc + 56);
    let mut n = low_bits(m0, len.min(56)).count_ones() + low_bits(m1, len.saturating_sub(56).min(56)).count_ones();
    let mut k = 112;
    while k < len {
        n += low_bits(window(a, sa + k) & window(b, sb + k) & window(c, sc + k), (len - k).min(56)).count_ones();
        k += 56;
    }
    n
}

/// Grid-aligned squares: dy = 0, corners (x+s, y), (x+s, y+s) on diagonal x - y, (x, y+s).
pub fn part1(f: &Input) -> i64 {
    let mut total = 0i64;
    for &t in &f.trees {
        let (x, y) = ((t & 0xFF) as usize, (t >> 8) as usize);
        let len = (f.width - 1 - x).min(f.height - 1 - y);
        if len == 0 {
            continue;
        }
        total += count_run(
            f.rows[y * STRIDE..][..STRIDE].as_ptr(), x + 1,
            f.cols[x * STRIDE..][..STRIDE].as_ptr(), y + 1,
            f.diags[(x + f.height - 1 - y) * STRIDE..][..STRIDE].as_ptr(), y + 1, len,
        ) as i64;
    }
    total
}

/// Squares at any rotation: every tree as the corner whose outgoing edge vector has dx >= 1, dy >= 0.
pub fn part2(f: &Input) -> i64 {
    let (w, h) = (f.width as isize, f.height as isize);
    let mut total = 0i64;
    for &t in &f.trees {
        let (x, y) = ((t & 0xFF) as isize, (t >> 8) as isize);
        if x >= w - 1 {
            continue; // no room for dx >= 1
        }
        // column x - dy must exist, the diagonal x - y - 2dy must exist, dx >= 1 must fit below row y + dy
        let dy_max = x.min(h - 2 - y).min((x - y + h - 1) / 2);
        if dy_max < 0 {
            continue;
        }
        // the dy range is validated once (the last row / column / diagonal it touches exist), then the loop
        // walks raw pointers: rows go down by one set, columns left by one, diagonals by two
        assert!((y + dy_max) < h && x - dy_max >= 0 && x - y - 2 * dy_max + h - 1 >= 0);
        let (row0, col0, diag0) = (
            f.rows[(y as usize) * STRIDE..].as_ptr(),
            f.cols[(x as usize) * STRIDE..].as_ptr(),
            f.diags[((x - y + h - 1) as usize) * STRIDE..].as_ptr(),
        );
        for dy in 0..=dy_max {
            let len = (w - 1 - x).min(h - 1 - y - dy) as usize;
            let o = dy * STRIDE as isize;
            // SAFETY: rows y..=y+dy_max, columns x-dy_max..=x and diagonals down to x-y-2dy_max+h-1 exist (asserted)
            let (r, c, d) = unsafe { (row0.offset(o), col0.offset(-o), diag0.offset(-2 * o)) };
            total += count_run(r, (x + 1) as usize, c, (y + 1) as usize, d, (y + dy + 1) as usize, len) as i64;
        }
    }
    total
}

#[cfg(test)]
mod tests {
    use super::*;
    fn grid(s: &str) -> Input {
        parse(s.replace('/', "\n").as_bytes())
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
            ("#...#/...../...../...../#...#", 1),
            (".#.../....#/...../#..../...#.", 1), ("....#../......./#....../......./......#/......./..#....", 1),
            ("#..#..#/......./......./#..#..#/......./......./#..#..#", 6),
            ("..#..../....#../.#....#/...#.../#....#./..#..../....#..", 6),
            ("#.###/.##.#/##.##/.#.#./.##.#", 5), ("#######/#######/#######/#######/#######/#######/#######", 196),
        ] {
            assert_eq!(part2(&grid(m)), want, "{m}");
        }
    }

    #[test]
    fn full_grid_matches_formula() {
        // n x n full grid: sum over s=1..n-1 of (n-s)^2 * s squares at any rotation
        let n = 150usize;
        let text = vec!["#".repeat(n); n].join("\n");
        let want: i64 = (1..n as i64).map(|s| (n as i64 - s).pow(2) * s).sum();
        assert_eq!(part2(&parse(text.as_bytes())), want);
        assert_eq!(part1(&parse(text.as_bytes())), (1..n as i64).map(|s| (n as i64 - s).pow(2)).sum::<i64>());
    }
}
