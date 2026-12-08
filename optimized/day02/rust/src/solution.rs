//! Day 2 (optimized set): letters are mapped to colour indexes 64 at a time with a byte shuffle (AVX-512BW);
//! part 1 sums every step cost with vector arithmetic (the previous colour is simply the previous byte, so there is
//! no loop-carried dependency); part 2 needs only the six colour counts (vector compare + popcount) followed by at
//! most six greedy moves. A portable scalar path is compiled when AVX-512BW is not available.

const PALETTE: &[u8; 6] = b"roygbv";
const COLOURS: i64 = 6;

/// Program as colour indexes 0..5: `codes[0]` is a sentinel 0 (the robot starts on red), the program is
/// `codes[1..=n]`, followed by 64 bytes of slack so full-width vector loads stay inside the buffer.
pub struct Input {
    codes: Vec<u8>,
    n: usize,
}

fn code_of(c: u8) -> Option<u8> {
    PALETTE.iter().position(|&p| p == c).map(|i| i as u8)
}

fn parse_generic(data: &[u8], codes: &mut Vec<u8>) -> usize {
    codes.truncate(1);
    for &c in data {
        if matches!(c, b'\n' | b'\r' | b' ') {
            continue;
        }
        codes.push(code_of(c).unwrap_or_else(|| panic!("unknown colour {:?}", c as char)));
    }
    let n = codes.len() - 1;
    codes.resize(n + 1 + 64, 0);
    n
}

#[cfg(target_feature = "avx512bw")]
mod simd {
    use std::arch::x86_64::*;

    // (letter >> 1) & 15 is distinct for r o y g b v (9 7 C 3 1 B): one table maps that nibble to the colour, a
    // second maps it back to the letter; a lane is valid iff the round trip reproduces the input byte.
    const TO_CODE: [i8; 16] = [-1, 4, -1, 3, -1, -1, -1, 1, -1, 0, -1, 5, 2, -1, -1, -1];
    const TO_LETTER: [u8; 16] = [0, b'b', 0, b'g', 0, 0, 0, b'o', 0, b'r', 0, b'v', b'y', 0, 0, 0];

    #[inline]
    pub fn lane_mask(remaining: usize) -> __mmask64 {
        if remaining >= 64 { !0 } else { (1u64 << remaining) - 1 }
    }

    /// Maps `s` into `out[0..s.len()]` (out has 64 bytes of slack); false if a byte is not a colour letter.
    pub fn map_codes(s: &[u8], out: &mut [u8]) -> bool {
        unsafe {
            let to_code = _mm512_broadcast_i32x4(_mm_loadu_si128(TO_CODE.as_ptr() as *const __m128i));
            let to_letter = _mm512_broadcast_i32x4(_mm_loadu_si128(TO_LETTER.as_ptr() as *const __m128i));
            let low4 = _mm512_set1_epi8(15);
            let mut i = 0;
            while i < s.len() {
                let m = lane_mask(s.len() - i);
                let v = _mm512_maskz_loadu_epi8(m, s.as_ptr().add(i) as *const i8);
                let nib = _mm512_and_si512(_mm512_srli_epi16(v, 1), low4);
                if _mm512_mask_cmpneq_epi8_mask(m, _mm512_shuffle_epi8(to_letter, nib), v) != 0 {
                    return false;
                }
                _mm512_storeu_si512(out.as_mut_ptr().add(i) as *mut __m512i, _mm512_shuffle_epi8(to_code, nib));
                i += 64;
            }
            true
        }
    }

    /// Sum of step costs: cur - prev, plus 6 when that is <= 0 (byte lanes, SAD into 64-bit lanes).
    pub fn cost_sum(codes: &[u8], n: usize) -> i64 {
        unsafe {
            let six = _mm512_set1_epi8(6);
            let zero = _mm512_setzero_si512();
            let mut acc = zero;
            let mut i = 0;
            while i < n {
                let m = lane_mask(n - i);
                let cur = _mm512_loadu_si512(codes.as_ptr().add(1 + i) as *const __m512i);
                let prev = _mm512_loadu_si512(codes.as_ptr().add(i) as *const __m512i);
                let d = _mm512_sub_epi8(cur, prev);
                let cost = _mm512_mask_add_epi8(d, _mm512_cmple_epi8_mask(d, zero), d, six);
                acc = _mm512_add_epi64(acc, _mm512_sad_epu8(_mm512_maskz_mov_epi8(m, cost), zero));
                i += 64;
            }
            _mm512_reduce_add_epi64(acc)
        }
    }

    pub fn counts(codes: &[u8], n: usize) -> [i64; 6] {
        let mut counts = [0i64; 6];
        unsafe {
            let mut i = 0;
            while i < n {
                let m = lane_mask(n - i);
                let v = _mm512_loadu_si512(codes.as_ptr().add(1 + i) as *const __m512i);
                for (k, c) in counts.iter_mut().enumerate() {
                    *c += _mm512_mask_cmpeq_epi8_mask(m, v, _mm512_set1_epi8(k as i8)).count_ones() as i64;
                }
                i += 64;
            }
        }
        counts
    }
}

pub fn parse(data: &[u8]) -> Input {
    let mut len = data.len();
    while len > 0 && matches!(data[len - 1], b'\n' | b'\r' | b' ') {
        len -= 1;
    }
    let mut codes = vec![0u8; len + 1 + 64];
    #[cfg(target_feature = "avx512bw")]
    if simd::map_codes(&data[..len], &mut codes[1..]) {
        return Input { codes, n: len };
    }
    let n = parse_generic(data, &mut codes);
    Input { codes, n }
}

fn step(from: i64, to: i64) -> i64 {
    let d = (to - from).rem_euclid(COLOURS);
    if d == 0 { COLOURS } else { d }
}

pub fn part1(input: &Input) -> i64 {
    #[cfg(target_feature = "avx512bw")]
    return simd::cost_sum(&input.codes, input.n);
    #[cfg(not(target_feature = "avx512bw"))]
    return input.codes[..=input.n].windows(2).map(|w| step(w[0] as i64, w[1] as i64)).sum();
}

/// Greedy reordering: standing on colour p the best instruction is p itself (a full lap), so all remaining p's
/// are consumed at once; then the next best is p-1 (distance 5), p-2 (4), ... Only the counts matter.
pub fn part2(input: &Input) -> i64 {
    #[cfg(target_feature = "avx512bw")]
    let mut counts = simd::counts(&input.codes, input.n);
    #[cfg(not(target_feature = "avx512bw"))]
    let mut counts = {
        let mut c = [0i64; 6];
        input.codes[1..=input.n].iter().for_each(|&x| c[x as usize] += 1);
        c
    };
    let (mut total, mut pos) = (0i64, 0i64);
    loop {
        total += COLOURS * std::mem::take(&mut counts[pos as usize]);
        let Some(next) = (1..COLOURS).map(|k| (pos - k).rem_euclid(COLOURS)).find(|&c| counts[c as usize] > 0) else {
            return total;
        };
        total += step(pos, next);
        counts[next as usize] -= 1;
        pos = next;
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn part1_examples() {
        for (p, want) in [("obbvb", 16), ("roygbv", 11), ("vbgyor", 30), ("vvvvvv", 35), ("obbvb\n", 16), ("ob b\nvb", 16)] {
            assert_eq!(part1(&parse(p.as_bytes())), want, "{p}");
        }
    }

    #[test]
    fn part2_examples() {
        for (p, want) in [("rybryb", 32), ("vrvbvg", 33), ("groovyyoyo", 55), ("roygbvroygbvroygbv", 103)] {
            assert_eq!(part2(&parse(p.as_bytes())), want, "{p}");
        }
    }

    #[test]
    fn long_program_matches_scalar() {
        let codes: Vec<i64> = (0..1000).map(|i| (i * 7 + i / 3) % 6).collect();
        let text: Vec<u8> = codes.iter().map(|&c| PALETTE[c as usize]).collect();
        let want: i64 = std::iter::once(0).chain(codes.iter().copied()).collect::<Vec<_>>().windows(2).map(|w| step(w[0], w[1])).sum();
        assert_eq!(part1(&parse(&text)), want);
    }
}
