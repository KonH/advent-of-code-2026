//! Day 4 (optimized set). A program of length p fits iff no two readable positions whose distance is a multiple
//! of p have different colours.
//! * Part 1 (4 010 barcodes of <= 8 symbols): a barcode is one u64 (one byte per symbol). For every distance d it
//!   is compared with itself shifted by d bytes (SWAR "both readable and different"), giving a bit mask of
//!   conflicting distances; the answer is the smallest p none of whose multiples conflicts. No per-symbol loops.
//! * Part 2 (one barcode of 20 000 symbols): periods are rejected with AVX-512 by comparing the barcode with
//!   itself shifted by p, 64 positions per instruction, stopping at the first conflict. A period that survives
//!   gets the exact check: f[i] = c[i] if readable else f[i - p] (the last readable colour of the class),
//!   vectorised 64 positions at a time (exact because a class may hide a conflict behind '?': "a ? b").

/// All barcodes as codes ('?' = 0, r o y g b v = 1..6) glued without line breaks (= part 2's barcode);
/// line i is `codes[starts[i]..starts[i + 1]]`; 128 zero bytes of slack follow the codes.
pub struct Input {
    codes: Vec<u8>,
    starts: Vec<u32>,
    size: usize,
}

const ONES: u64 = 0x0101_0101_0101_0101;
const HIGH: u64 = 0x8080_8080_8080_8080;

/// Per byte: high bit set iff the byte is non-zero (bytes are <= 7, so adding 0x7F never carries).
#[inline(always)]
fn non_zero(x: u64) -> u64 {
    (x + 0x7F * ONES) & HIGH
}

/// MULTIPLES[p] = bits p, 2p, 3p, ... below 64.
const MULTIPLES: [u64; 9] = {
    let mut m = [0u64; 9];
    let mut p = 1;
    while p <= 8 {
        let mut d = p;
        while d < 64 {
            m[p] |= 1 << d;
            d += p;
        }
        p += 1;
    }
    m
};

#[allow(dead_code)] // used by the portable (non-AVX-512) parser
fn code_of(b: u8) -> Option<u8> {
    match b {
        b'?' => Some(0),
        _ => b"roygbv".iter().position(|&c| c == b).map(|i| i as u8 + 1),
    }
}

pub fn parse(data: &[u8]) -> Input {
    let mut codes = Vec::with_capacity(data.len() + 128);
    let mut starts = Vec::with_capacity(data.len() / 4 + 2);
    let mut in_line = false;
    #[cfg(all(target_feature = "avx512bw", target_feature = "avx512vbmi2"))]
    unsafe {
        use std::arch::x86_64::*;
        // (c >> 1) & 15 separates '?' (F) and r o y g b v (9 7 C 3 1 B): shuffle to the code, and back to the
        // character for validation
        const TO_CODE: [u8; 16] = [0xFF, 5, 0xFF, 4, 0xFF, 0xFF, 0xFF, 2, 0xFF, 1, 0xFF, 6, 3, 0xFF, 0xFF, 0];
        const TO_CHAR: [u8; 16] = [0, b'b', 0, b'g', 0, 0, 0, b'o', 0, b'r', 0, b'v', b'y', 0, 0, b'?'];
        let to_code = _mm512_broadcast_i32x4(_mm_loadu_si128(TO_CODE.as_ptr() as *const __m128i));
        let to_char = _mm512_broadcast_i32x4(_mm_loadu_si128(TO_CHAR.as_ptr() as *const __m128i));
        let (nl, cr, low4) = (_mm512_set1_epi8(b'\n' as i8), _mm512_set1_epi8(b'\r' as i8), _mm512_set1_epi8(15));
        let out: *mut u8 = codes.as_mut_ptr();
        let mut n = 0usize;
        let mut i = 0;
        while i < data.len() {
            let lanes: u64 = if data.len() - i >= 64 { !0 } else { (1u64 << (data.len() - i)) - 1 };
            let v = _mm512_maskz_loadu_epi8(lanes, data.as_ptr().add(i) as *const i8);
            let nib = _mm512_and_si512(_mm512_srli_epi16(v, 1), low4);
            let sep = (_mm512_cmpeq_epi8_mask(v, nl) | _mm512_cmpeq_epi8_mask(v, cr)) & lanes;
            let sym = lanes & !sep;
            assert!(_mm512_mask_cmpneq_epi8_mask(sym, _mm512_shuffle_epi8(to_char, nib), v) == 0, "bad symbol");
            // drop the separators (VBMI2 compress) and record where every line starts
            _mm512_mask_compressstoreu_epi8(out.add(n) as *mut i8, sym, _mm512_shuffle_epi8(to_code, nib));
            let mut first = sym & !((sym << 1) | in_line as u64);
            while first != 0 {
                let k = first.trailing_zeros();
                starts.push((n + (sym & ((1u64 << k) - 1)).count_ones() as usize) as u32);
                first &= first - 1;
            }
            in_line = lanes == !0 && sym >> 63 != 0;
            n += sym.count_ones() as usize;
            i += 64;
        }
        codes.set_len(n);
    }
    #[cfg(not(all(target_feature = "avx512bw", target_feature = "avx512vbmi2")))]
    for &b in data {
        if b == b'\n' || b == b'\r' {
            in_line = false;
            continue;
        }
        if !in_line {
            starts.push(codes.len() as u32);
            in_line = true;
        }
        codes.push(code_of(b).unwrap_or_else(|| panic!("bad symbol {:?}", b as char)));
    }
    let _ = in_line;
    let size = codes.len();
    starts.push(size as u32);
    codes.resize(size + 128, 0);
    Input { codes, starts, size }
}

/// n <= 8 symbols in the low bytes of x (the rest zero).
#[inline(always)]
fn min_period_word(x: u64, n: usize) -> usize {
    let nx = non_zero(x);
    let mut conflicts = 0u64;
    for d in 1..n {
        let y = x >> (8 * d);
        conflicts |= (((nx & non_zero(y) & non_zero(x ^ y)) != 0) as u64) << d;
    }
    (1..n).find(|&p| conflicts & MULTIPLES[p] == 0).unwrap_or(n.max(1))
}

/// Direct conflict between positions i and i + p (both < n)? `c` must have 64 readable bytes past n.
fn pair_conflict(c: &[u8], n: usize, p: usize) -> bool {
    #[cfg(target_feature = "avx512bw")]
    unsafe {
        use std::arch::x86_64::*;
        let mut i = 0;
        while i + p < n {
            let left = n - p - i;
            let lanes: u64 = if left >= 64 { !0 } else { (1u64 << left) - 1 };
            let a = _mm512_loadu_si512(c.as_ptr().add(i) as *const __m512i);
            let b = _mm512_loadu_si512(c.as_ptr().add(i + p) as *const __m512i);
            if _mm512_mask_cmpneq_epi8_mask(lanes & _mm512_test_epi8_mask(a, a) & _mm512_test_epi8_mask(b, b), a, b) != 0 {
                return true;
            }
            i += 64;
        }
        return false;
    }
    #[allow(unreachable_code)]
    (0..n - p).any(|i| c[i] != 0 && c[i + p] != 0 && c[i] != c[i + p])
}

/// Exact check: class-wise "last readable colour" propagation. `f` has room for n + 64 bytes.
fn fits_exact(c: &[u8], n: usize, p: usize, f: &mut [u8]) -> bool {
    f[..p.min(n)].copy_from_slice(&c[..p.min(n)]);
    let mut i = p;
    #[cfg(target_feature = "avx512bw")]
    if p >= 64 {
        unsafe {
            use std::arch::x86_64::*;
            while i + 64 <= n {
                let cur = _mm512_loadu_si512(c.as_ptr().add(i) as *const __m512i);
                let prev = _mm512_loadu_si512(f.as_ptr().add(i - p) as *const __m512i);
                let readable = _mm512_test_epi8_mask(cur, cur);
                if _mm512_mask_cmpneq_epi8_mask(readable & _mm512_test_epi8_mask(prev, prev), cur, prev) != 0 {
                    return false;
                }
                _mm512_storeu_si512(f.as_mut_ptr().add(i) as *mut __m512i, _mm512_mask_blend_epi8(readable, prev, cur));
                i += 64;
            }
        }
    }
    while i < n {
        let prev = f[i - p];
        if c[i] != 0 && prev != 0 && c[i] != prev {
            return false;
        }
        f[i] = if c[i] != 0 { c[i] } else { prev };
        i += 1;
    }
    true
}

/// Shortest program for the barcode `c[..n]` (c has 64 bytes of slack).
pub fn min_period(c: &[u8], n: usize) -> usize {
    let mut f = vec![0u8; n + 64];
    (1..n).find(|&p| !pair_conflict(c, n, p) && fits_exact(c, n, p, &mut f)).unwrap_or(n.max(1))
}

fn line_period(c: &[u8], start: usize, n: usize) -> i64 {
    if n <= 8 {
        let x = u64::from_le_bytes(c[start..start + 8].try_into().unwrap());
        let x = if n == 8 { x } else { x & ((1u64 << (8 * n)) - 1) };
        min_period_word(x, n) as i64
    } else {
        min_period(&c[start..], n) as i64
    }
}

/// Eight barcodes per step with AVX-512: gather their words (line starts as gather indexes), zero the bytes past
/// each length with a variable shift, build the conflict-distance masks for d = 1..7 lane-parallel and pick the
/// smallest period whose multiples are conflict-free. Lines longer than 8 symbols use the general routine.
pub fn part1(input: &Input) -> i64 {
    let (c, st) = (&input.codes, &input.starts);
    let lines = st.len() - 1;
    let mut total = 0i64;
    let mut l = 0;
    #[cfg(target_feature = "avx512f")]
    unsafe {
        use std::arch::x86_64::*;
        let high = _mm512_set1_epi64(HIGH as i64);
        let bias = _mm512_set1_epi64((0x7F * ONES) as i64);
        let nz = |v: __m512i| _mm512_and_si512(_mm512_add_epi64(v, bias), high);
        let mut acc = _mm512_setzero_si512();
        while l + 8 <= lines {
            let s0 = _mm256_loadu_si256(st.as_ptr().add(l) as *const __m256i);
            let s1 = _mm256_loadu_si256(st.as_ptr().add(l + 1) as *const __m256i);
            let n = _mm512_cvtepu32_epi64(_mm256_sub_epi32(s1, s0));
            let long_lines = _mm512_cmpgt_epu64_mask(n, _mm512_set1_epi64(8));
            // all-ones >> (64 - 8n) keeps the low n bytes (shift counts >= 64 give 0)
            let keep = _mm512_srlv_epi64(_mm512_set1_epi64(-1), _mm512_sub_epi64(_mm512_set1_epi64(64), _mm512_slli_epi64::<3>(n)));
            let x = _mm512_and_si512(_mm512_i32gather_epi64::<1>(s0, c.as_ptr() as *const i64), keep);
            let nx = nz(x);
            let mut conflicts = _mm512_setzero_si512();
            macro_rules! dist {
                ($d:literal) => {{
                    let y = _mm512_srli_epi64::<{ 8 * $d }>(x);
                    let hit = _mm512_test_epi64_mask(_mm512_and_si512(nx, nz(y)), nz(_mm512_xor_si512(x, y)));
                    conflicts = _mm512_mask_or_epi64(conflicts, hit, conflicts, _mm512_set1_epi64(1 << $d));
                }};
            }
            dist!(1); dist!(2); dist!(3); dist!(4); dist!(5); dist!(6); dist!(7);
            // answer = max(n, 1), lowered to every p < n whose multiples are conflict-free (largest p first)
            let mut ans = _mm512_max_epu64(n, _mm512_set1_epi64(1));
            for p in (1..=7).rev() {
                let ok = _mm512_testn_epi64_mask(conflicts, _mm512_set1_epi64(MULTIPLES[p] as i64))
                    & _mm512_cmpgt_epu64_mask(n, _mm512_set1_epi64(p as i64));
                ans = _mm512_mask_mov_epi64(ans, ok, _mm512_set1_epi64(p as i64));
            }
            acc = _mm512_add_epi64(acc, _mm512_maskz_mov_epi64(!long_lines, ans));
            let mut m = long_lines;
            while m != 0 {
                let k = l + m.trailing_zeros() as usize;
                total += min_period(&c[st[k] as usize..], (st[k + 1] - st[k]) as usize) as i64;
                m &= m - 1;
            }
            l += 8;
        }
        total += _mm512_reduce_add_epi64(acc);
    }
    for k in l..lines {
        total += line_period(c, st[k] as usize, (st[k + 1] - st[k]) as usize);
    }
    total
}

pub fn part2(input: &Input) -> i64 {
    min_period(&input.codes, input.size) as i64
}

#[cfg(test)]
mod tests {
    use super::*;

    const EXAMPLE: &str = "rgbrgbrgbr\n?rv\no??v???y\n??bg?v??\n??b?????\n???\n";
    const EXAMPLE2: &str = "rro??\n?g\n?g???\n??r?????\n??g?\n??\nyy?v?o\n???v\nb?g??\n?y??v?or\n????r?o\n??\n?????\n?r??v?r\n";

    #[test]
    fn examples() {
        let input = parse(EXAMPLE.as_bytes());
        let periods: Vec<usize> =
            input.starts.windows(2).map(|w| min_period(&input.codes[w[0] as usize..], (w[1] - w[0]) as usize)).collect();
        assert_eq!(periods, [3, 2, 5, 4, 1, 1]);
        assert_eq!(part1(&input), 16);
        assert_eq!(part2(&parse(EXAMPLE2.as_bytes())), 16);
        assert_eq!(part1(&parse(b"r?b\n")), 3); // conflict hidden behind '?'
    }

    #[test]
    fn random_against_brute_force() {
        let mut seed = 12345u64;
        let mut rnd = |m: usize| {
            seed = seed.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407);
            ((seed >> 33) % m as u64) as usize
        };
        let (mut many, mut many_want) = (String::new(), 0i64);
        for t in 0..600 {
            let short = t >= 300;
            let n = if short { 1 + rnd(12) } else { 1 + rnd(400) };
            let period = 1 + rnd(if short { 6 } else { 150 });
            let base: Vec<u8> = (0..period).map(|_| b"roygbv"[rnd(6)]).collect();
            let text: Vec<u8> = (0..n)
                .map(|i| if rnd(100) < if short { 50 } else { 80 } { b'?' } else if rnd(100) < 2 { b"roygbv"[rnd(6)] } else { base[i % period] })
                .collect();
            let want = (1..n)
                .find(|&p| (0..n).all(|i| (i + p..n).step_by(p).all(|j| text[i] == b'?' || text[j] == b'?' || text[i] == text[j])))
                .unwrap_or(n.max(1)) as i64;
            let s = String::from_utf8(text).unwrap();
            if short {
                many += &s;
                many.push('\n');
                many_want += want;
            } else {
                assert_eq!(part2(&parse(s.as_bytes())), want, "{s}");
            }
        }
        assert_eq!(part1(&parse(many.as_bytes())), many_want);
        let _ = code_of(b'r');
    }
}
