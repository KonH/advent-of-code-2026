//! Day 1 (optimized set): parsing and counting are fused into one pass that fills a dense histogram
//! (`counts[id]`); the three most / least frequent IDs are then found with a chunked scan that only does scalar
//! work when a count can enter the current top three.

/// Dense histogram: `counts[id]` = number of occurrences; the length is a multiple of 16, zero-padded.
pub struct Input {
    counts: Vec<u32>,
}

fn bump(counts: &mut Vec<u32>, v: usize) {
    if v >= counts.len() {
        let len = ((v | 15) + 1).max(2 * counts.len());
        counts.resize(len, 0);
    }
    counts[v] += 1;
}

/// General parser: whitespace-separated non-negative integers of any width.
fn parse_generic(s: &[u8], counts: &mut Vec<u32>) {
    let mut i = 0;
    while i < s.len() {
        let mut d = s[i].wrapping_sub(b'0');
        if d > 9 {
            assert!(s[i].is_ascii_whitespace(), "unexpected byte {:?}", s[i] as char);
            i += 1;
            continue;
        }
        let mut v = 0usize;
        while d <= 9 {
            v = v * 10 + d as usize;
            i += 1;
            d = if i < s.len() { s[i].wrapping_sub(b'0') } else { 255 };
        }
        bump(counts, v);
    }
}

/// Fast path for the real format: 4-byte records "ddd\n". Returns false if the text has another shape.
fn parse_fixed3(s: &[u8], counts: &mut [u32]) -> bool {
    if s.len() % 4 != 0 {
        return false;
    }
    let mut i = 0;
    #[cfg(target_feature = "avx2")]
    unsafe {
        use std::arch::x86_64::*;
        let zero = _mm256_set1_epi8(b'0' as i8);
        let nl_pos = _mm256_set1_epi32(0xFF00_0000u32 as i32);
        let expect = _mm256_set1_epi32(0x0A00_0000);
        let nine = _mm256_set1_epi8(9);
        let weights = _mm256_set1_epi32(0x0001_0A64); // 100, 10, 1, 0
        let ones = _mm256_set1_epi16(1);
        while i + 32 <= s.len() {
            let v = _mm256_loadu_si256(s.as_ptr().add(i) as *const __m256i);
            let digits = _mm256_andnot_si256(nl_pos, _mm256_sub_epi8(v, zero));
            let bad = _mm256_or_si256(
                _mm256_xor_si256(_mm256_and_si256(v, nl_pos), expect), // newline in place?
                _mm256_subs_epu8(digits, nine),                        // digit > 9?
            );
            if _mm256_testz_si256(bad, bad) == 0 {
                return false;
            }
            let vals = _mm256_madd_epi16(_mm256_maddubs_epi16(digits, weights), ones);
            let mut out = [0u32; 8];
            _mm256_storeu_si256(out.as_mut_ptr() as *mut __m256i, vals);
            for x in out {
                *counts.get_unchecked_mut(x as usize) += 1; // x < 1000 <= counts.len()
            }
            i += 32;
        }
    }
    for r in s[i..].chunks_exact(4) {
        let (a, b, c) = (r[0].wrapping_sub(b'0'), r[1].wrapping_sub(b'0'), r[2].wrapping_sub(b'0'));
        if r[3] != b'\n' || a > 9 || b > 9 || c > 9 {
            return false;
        }
        counts[a as usize * 100 + b as usize * 10 + c as usize] += 1;
    }
    true
}

pub fn parse(data: &[u8]) -> Input {
    let mut counts = vec![0u32; 1024];
    if !parse_fixed3(data, &mut counts) {
        counts.iter_mut().for_each(|c| *c = 0);
        parse_generic(data, &mut counts);
    }
    Input { counts }
}

/// Top three by `better(count, third)`, scanning IDs in increasing order (so ties keep the smaller ID).
/// `cand` is a cheap branch-free test used on whole 16-count chunks (vectorised by LLVM).
#[inline(always)]
fn top3(counts: &[u32], init: u32, better: impl Fn(u32, u32) -> bool) -> i64 {
    let (mut cnt, mut id) = ([init; 3], [0usize; 3]);
    for (ci, chunk) in counts.chunks_exact(16).enumerate() {
        let third = cnt[2];
        if chunk.iter().fold(false, |acc, &x| acc | better(x, third)) {
            for (k, &x) in chunk.iter().enumerate() {
                if !better(x, cnt[2]) {
                    continue;
                }
                let i = ci * 16 + k;
                if better(x, cnt[0]) {
                    (cnt, id) = ([x, cnt[0], cnt[1]], [i, id[0], id[1]]);
                } else if better(x, cnt[1]) {
                    (cnt, id) = ([cnt[0], x, cnt[1]], [id[0], i, id[1]]);
                } else {
                    (cnt[2], id[2]) = (x, i);
                }
            }
        }
    }
    id.iter().map(|&i| i as i64).product()
}

/// The three IDs that occur most often (ties: smaller ID first).
pub fn part1(input: &Input) -> i64 {
    top3(&input.counts, 0, |x, t| x > t)
}

/// The three IDs (that occur at all) that occur least often (ties: smaller ID first).
pub fn part2(input: &Input) -> i64 {
    // 0 < x < t  <=>  x - 1 < t - 1 with unsigned wrap-around (count 0 becomes the largest value)
    top3(&input.counts, u32::MAX, |x, t| x.wrapping_sub(1) < t.wrapping_sub(1))
}

#[cfg(test)]
mod tests {
    use super::*;

    const EXAMPLE: &[u8] = b"57\n57\n55\n57\n76\n78\n57\n45\n43\n78\n43\n76\n43\n78\n57\n45\n57\n76\n43\n43\n76\n";

    #[test]
    fn examples() {
        assert_eq!(part1(&parse(EXAMPLE)), 186276);
        assert_eq!(part2(&parse(EXAMPLE)), 193050);
        let one_line = b"57 57 55 57 76 78 57 45 43 78 43 76 43 78 57 45 57 76 43 43 76";
        assert_eq!(part1(&parse(one_line)), 186276);
        assert_eq!(part2(&parse(b"5000 5000 70000 70000 70000 3 3 3 3 9 9")), 9 * 5000 * 70000);
    }

    #[test]
    fn fixed_width_fast_path() {
        // 3-digit IDs, one per line: the AVX2 path (more than 32 bytes) must agree with the generic parser
        let text: Vec<u8> = (0..300).flat_map(|i| format!("{}\n", 100 + (i * 37) % 900).into_bytes()).collect();
        let mut generic = vec![0u32; 1024];
        parse_generic(&text, &mut generic);
        assert_eq!(parse(&text).counts, generic);
    }
}
