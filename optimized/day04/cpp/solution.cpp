// Day 4, optimized. A program of length p fits iff no two readable positions at a distance that is a multiple of p
// have different colours.
//  * Part 1 (4 010 barcodes of <= 8 symbols): a barcode is one 64-bit word (one byte per symbol). For every
//    distance d the word is compared with itself shifted by d bytes (SWAR: "both readable and different" per byte),
//    giving a bit mask of conflicting distances; the answer is the smallest p none of whose multiples conflicts.
//    No loops over symbols, no branches per symbol.
//  * Part 2 (one barcode of 20 000 symbols): candidate periods are rejected with AVX-512 by comparing the barcode
//    with itself shifted by p, 64 positions per instruction, stopping at the first conflict - almost every wrong
//    period dies in the first vector. A period that survives that pair test gets the exact check: walk each class
//    keeping its last readable colour, f[i] = c[i] ? c[i] : f[i - p], 64 positions at a time (exact because a
//    class may hide a conflict behind '?': "a ? b").
#include "solution.hpp"

#include <immintrin.h>

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <stdexcept>

namespace day04 {

namespace {

// (c >> 1) & 15 separates '?' (F) and r o y g b v (9 7 C 3 1 B); one shuffle maps that nibble to the code, a second
// back to the character, so a lane is valid iff the round trip reproduces the input byte.
alignas(16) constexpr std::uint8_t kToCode[16] = {0xFF, 5, 0xFF, 4, 0xFF, 0xFF, 0xFF, 2, 0xFF, 1, 0xFF, 6, 3, 0xFF, 0xFF, 0};
alignas(16) constexpr std::uint8_t kToChar[16] = {0, 'b', 0, 'g', 0, 0, 0, 'o', 0, 'r', 0, 'v', 'y', 0, 0, '?'};

constexpr std::uint64_t kOnes = 0x0101010101010101ull, kHigh = 0x8080808080808080ull;

// Per byte: high bit set iff the byte is non-zero (all bytes are <= 7, so x + 0x7F never carries).
constexpr std::uint64_t nonZero(std::uint64_t x) { return (x + 0x7F * kOnes) & kHigh; }

// multiples[p] = bits p, 2p, 3p, ... below 64 (distances that must be conflict-free for period p)
constexpr auto kMultiples = [] {
    std::array<std::uint64_t, 9> m{};
    for (int p = 1; p <= 8; ++p)
        for (int d = p; d < 64; d += p) m[p] |= std::uint64_t{1} << d;
    return m;
}();

int minPeriodWord(std::uint64_t x, int n) {  // n <= 8 symbols in the low bytes of x, the rest zero
    std::uint64_t conflicts = 0;
    const std::uint64_t nx = nonZero(x);
    for (int d = 1; d < n; ++d) {
        const std::uint64_t y = x >> (8 * d);
        conflicts |= std::uint64_t{(nx & nonZero(y) & nonZero(x ^ y)) != 0} << d;
    }
    for (int p = 1; p < n; ++p)
        if ((conflicts & kMultiples[p]) == 0) return p;
    return std::max(n, 1);
}

// Exact check for one period: class-wise "last readable colour" propagation.
bool fitsExact(const std::uint8_t* c, int n, int p, std::uint8_t* f) {
    std::memcpy(f, c, static_cast<std::size_t>(std::min(p, n)));
    int i = p;
    if (p >= 64) {
        for (; i + 64 <= n; i += 64) {
            const __m512i cur = _mm512_loadu_si512(c + i), prev = _mm512_loadu_si512(f + i - p);
            const __mmask64 readable = _mm512_test_epi8_mask(cur, cur);
            if (_mm512_mask_cmpneq_epi8_mask(readable & _mm512_test_epi8_mask(prev, prev), cur, prev)) return false;
            _mm512_storeu_si512(f + i, _mm512_mask_blend_epi8(readable, prev, cur));
        }
    }
    for (; i < n; ++i) {
        const std::uint8_t prev = f[i - p];
        if (c[i] && prev && c[i] != prev) return false;
        f[i] = c[i] ? c[i] : prev;
    }
    return true;
}

// Is there a direct conflict between positions i and i + p (both < n)? Loads may read up to 64 bytes past n (the
// code buffer has slack; for part 1 lines that is the next line), so the last vector is masked.
bool pairConflict(const std::uint8_t* c, int n, int p) {
    for (int i = 0; i + p < n; i += 64) {
        const int left = n - p - i;
        const __mmask64 lanes = left >= 64 ? ~__mmask64{0} : (__mmask64{1} << left) - 1;
        const __m512i a = _mm512_loadu_si512(c + i), b = _mm512_loadu_si512(c + i + p);
        if (_mm512_mask_cmpneq_epi8_mask(lanes & _mm512_test_epi8_mask(a, a) & _mm512_test_epi8_mask(b, b), a, b))
            return true;
    }
    return false;
}

}  // namespace

int minPeriod(const std::uint8_t* c, int n) {
    std::vector<std::uint8_t> f(static_cast<std::size_t>(n) + 64);
    for (int p = 1; p < n; ++p)
        if (!pairConflict(c, n, p) && fitsExact(c, n, p, f.data())) return p;
    return std::max(n, 1);
}

Input parse(std::string_view text) {
    Input in;
    const std::size_t len = text.size();
    in.codes.resize(len + 128);
    in.lineStart.reserve(len / 4 + 2);
    const auto* s = reinterpret_cast<const std::uint8_t*>(text.data());
    std::uint8_t* out = in.codes.data();
    const __m512i toCode = _mm512_broadcast_i32x4(_mm_load_si128(reinterpret_cast<const __m128i*>(kToCode)));
    const __m512i toChar = _mm512_broadcast_i32x4(_mm_load_si128(reinterpret_cast<const __m128i*>(kToChar)));
    const __m512i nl = _mm512_set1_epi8('\n'), cr = _mm512_set1_epi8('\r'), low4 = _mm512_set1_epi8(15);
    std::size_t n = 0;
    bool inLine = false;
    for (std::size_t i = 0; i < len; i += 64) {
        const __mmask64 lanes = len - i >= 64 ? ~__mmask64{0} : (__mmask64{1} << (len - i)) - 1;
        const __m512i v = _mm512_maskz_loadu_epi8(lanes, s + i);
        const __m512i nib = _mm512_and_si512(_mm512_srli_epi16(v, 1), low4);
        const __mmask64 sep = (_mm512_cmpeq_epi8_mask(v, nl) | _mm512_cmpeq_epi8_mask(v, cr)) & lanes;
        const __mmask64 sym = lanes & ~sep;
        if (_mm512_mask_cmpneq_epi8_mask(sym, _mm512_shuffle_epi8(toChar, nib), v)) throw std::invalid_argument("bad symbol");
        // drop the separators (VBMI2 compress) and record where every line starts
        _mm512_mask_compressstoreu_epi8(out + n, sym, _mm512_shuffle_epi8(toCode, nib));
        for (std::uint64_t starts = sym & ~((sym << 1) | std::uint64_t{inLine}); starts; starts &= starts - 1) {
            const auto k = static_cast<unsigned>(std::countr_zero(starts));
            in.lineStart.push_back(static_cast<std::uint32_t>(n + std::popcount(sym & ((std::uint64_t{1} << k) - 1))));
        }
        inLine = lanes == ~__mmask64{0} ? (sym >> 63) != 0 : false;
        n += static_cast<std::size_t>(std::popcount(sym));
    }
    in.lineStart.push_back(static_cast<std::uint32_t>(n));
    in.size = n;
    std::memset(out + n, 0, in.codes.size() - n);
    return in;
}

// Eight barcodes per step: gather their words (AVX-512 gather with the line starts as indexes), zero the bytes past
// each length with a variable shift, build the conflict-distance masks for d = 1..7 lane-parallel, then pick the
// smallest period whose multiples are conflict-free. Lines longer than 8 symbols use the general routine.
std::int64_t part1(const Input& in) {
    const std::uint8_t* c = in.codes.data();
    const std::uint32_t* st = in.lineStart.data();
    const std::size_t lines = in.lineStart.size() - 1;
    const __m512i high = _mm512_set1_epi64(static_cast<long long>(kHigh));
    const __m512i bias = _mm512_set1_epi64(static_cast<long long>(0x7F * kOnes));
    auto nz = [&](__m512i v) { return _mm512_and_si512(_mm512_add_epi64(v, bias), high); };
    __m512i acc = _mm512_setzero_si512();
    std::int64_t total = 0;
    std::size_t l = 0;
    for (; l + 8 <= lines; l += 8) {
        const __m256i s0 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(st + l));
        const __m256i s1 = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(st + l + 1));
        const __m512i n = _mm512_cvtepu32_epi64(_mm256_sub_epi32(s1, s0));
        const __mmask8 longLines = _mm512_cmpgt_epu64_mask(n, _mm512_set1_epi64(8));
        // all-ones >> (64 - 8n): keeps the low n bytes (shift counts >= 64 give 0)
        const __m512i keep = _mm512_srlv_epi64(_mm512_set1_epi64(-1), _mm512_sub_epi64(_mm512_set1_epi64(64), _mm512_slli_epi64(n, 3)));
        const __m512i x = _mm512_and_si512(_mm512_i32gather_epi64(s0, c, 1), keep);
        const __m512i nx = nz(x);
        __m512i conflicts = _mm512_setzero_si512();
#define DAY04_DIST(d)                                                                                            \
        {                                                                                                        \
            const __m512i y = _mm512_srli_epi64(x, 8 * (d));                                                     \
            const __mmask8 hit = _mm512_test_epi64_mask(_mm512_and_si512(nx, nz(y)), nz(_mm512_xor_si512(x, y))); \
            conflicts = _mm512_mask_or_epi64(conflicts, hit, conflicts, _mm512_set1_epi64(1 << (d)));            \
        }
        DAY04_DIST(1) DAY04_DIST(2) DAY04_DIST(3) DAY04_DIST(4) DAY04_DIST(5) DAY04_DIST(6) DAY04_DIST(7)
#undef DAY04_DIST
        // answer = max(n, 1), lowered to every p < n whose multiples are conflict-free (largest p first)
        __m512i ans = _mm512_max_epu64(n, _mm512_set1_epi64(1));
        for (int p = 7; p >= 1; --p) {
            const __mmask8 ok = _mm512_testn_epi64_mask(conflicts, _mm512_set1_epi64(static_cast<long long>(kMultiples[p]))) &
                                _mm512_cmpgt_epu64_mask(n, _mm512_set1_epi64(p));
            ans = _mm512_mask_mov_epi64(ans, ok, _mm512_set1_epi64(p));
        }
        acc = _mm512_add_epi64(acc, _mm512_maskz_mov_epi64(static_cast<__mmask8>(~longLines), ans));
        for (unsigned m = longLines; m; m &= m - 1) {
            const std::size_t k = l + static_cast<std::size_t>(std::countr_zero(m));
            total += minPeriod(c + st[k], static_cast<int>(st[k + 1] - st[k]));
        }
    }
    total += _mm512_reduce_add_epi64(acc);
    for (; l < lines; ++l) {
        const int start = static_cast<int>(st[l]), n = static_cast<int>(st[l + 1]) - start;
        if (n <= 8) {
            std::uint64_t x;
            std::memcpy(&x, c + start, 8);
            total += minPeriodWord(_bzhi_u64(x, static_cast<unsigned>(8 * n)), n);
        } else {
            total += minPeriod(c + start, n);
        }
    }
    return total;
}

std::int64_t part2(const Input& in) { return minPeriod(in.codes.data(), static_cast<int>(in.size)); }

}  // namespace day04
