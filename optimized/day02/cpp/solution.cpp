// Day 2, optimized: letters are mapped to colour indexes 64 at a time with a byte shuffle (AVX-512BW); part 1 sums
// all step costs with vector arithmetic (no loop-carried dependency: the previous colour is just the previous byte);
// part 2 needs only the six colour counts (vector compare + popcount) followed by at most six greedy moves.
#include "solution.hpp"

#include <immintrin.h>

#include <array>
#include <stdexcept>
#include <string>
#include <utility>

namespace day02 {

namespace {

constexpr int kColours = 6;

// (letter >> 1) & 15 is distinct for r o y g b v: 9 7 C 3 1 B. One table maps that nibble to the colour index,
// a second maps it back to the letter, so a lane is valid iff the round trip reproduces the input byte.
constexpr std::array<std::int8_t, 16> kNibbleToCode = {-1, 4, -1, 3, -1, -1, -1, 1, -1, 0, -1, 5, 2, -1, -1, -1};
constexpr std::array<std::int8_t, 16> kNibbleToLetter = {0, 'b', 0, 'g', 0, 0, 0, 'o', 0, 'r', 0, 'v', 'y', 0, 0, 0};

__m512i broadcastTable(const std::array<std::int8_t, 16>& t) {
    return _mm512_broadcast_i32x4(_mm_loadu_si128(reinterpret_cast<const __m128i*>(t.data())));
}

__mmask64 laneMask(std::size_t remaining) {
    return remaining >= 64 ? ~__mmask64{0} : (__mmask64{1} << remaining) - 1;
}

constexpr int step(int from, int to) {
    const int d = (to - from + kColours) % kColours;
    return d == 0 ? kColours : d;
}

// General layout (whitespace anywhere): scalar table lookup.
void parseGeneric(std::string_view text, Input& in) {
    std::size_t n = 0;
    for (unsigned char c : text) {
        if (c == '\n' || c == '\r' || c == ' ') continue;
        const std::size_t pos = palette.find(static_cast<char>(c));
        if (pos == std::string_view::npos) throw std::invalid_argument(std::string("unknown colour ") + static_cast<char>(c));
        in.codes[1 + n++] = static_cast<std::uint8_t>(pos);
    }
    in.n = n;
}

}  // namespace

Input parse(std::string_view text) {
    Input in;
    std::size_t len = text.size();
    while (len > 0 && (text[len - 1] == '\n' || text[len - 1] == '\r' || text[len - 1] == ' ')) --len;
    in.codes = std::make_unique_for_overwrite<std::uint8_t[]>(len + 1 + 64);
    in.codes[0] = 0;
    in.n = len;
    const auto* s = reinterpret_cast<const std::uint8_t*>(text.data());
    const __m512i toCode = broadcastTable(kNibbleToCode), toLetter = broadcastTable(kNibbleToLetter);
    const __m512i low4 = _mm512_set1_epi8(15);
    for (std::size_t i = 0; i < len; i += 64) {
        const __mmask64 m = laneMask(len - i);
        const __m512i v = _mm512_maskz_loadu_epi8(m, s + i);
        const __m512i nib = _mm512_and_si512(_mm512_srli_epi16(v, 1), low4);
        if (_mm512_mask_cmpneq_epi8_mask(m, _mm512_shuffle_epi8(toLetter, nib), v) != 0) {  // not a single line
            parseGeneric(text, in);
            return in;
        }
        _mm512_storeu_si512(in.codes.get() + 1 + i, _mm512_shuffle_epi8(toCode, nib));
    }
    return in;
}

// cost(prev, cur) = cur - prev, plus 6 when that is <= 0. Byte lanes, summed with SAD into 64-bit lanes.
std::int64_t part1(const Input& in) {
    const std::uint8_t* c = in.codes.get();
    const __m512i six = _mm512_set1_epi8(kColours), zero = _mm512_setzero_si512();
    __m512i acc = zero;
    for (std::size_t i = 0; i < in.n; i += 64) {
        const __mmask64 m = laneMask(in.n - i);
        const __m512i cur = _mm512_loadu_si512(c + 1 + i), prev = _mm512_loadu_si512(c + i);
        const __m512i d = _mm512_sub_epi8(cur, prev);
        const __m512i cost = _mm512_mask_add_epi8(d, _mm512_cmple_epi8_mask(d, zero), d, six);
        acc = _mm512_add_epi64(acc, _mm512_sad_epu8(_mm512_maskz_mov_epi8(m, cost), zero));
    }
    return _mm512_reduce_add_epi64(acc);
}

// Greedy reordering: standing on colour p the best instruction is p itself (a full lap), so all remaining p's are
// consumed at once; then the next best is p-1 (distance 5), p-2 (4), ... Only the counts matter.
std::int64_t part2(const Input& in) {
    const std::uint8_t* c = in.codes.get() + 1;
    std::array<std::int64_t, kColours> counts{};
    for (std::size_t i = 0; i < in.n; i += 64) {
        const __mmask64 m = laneMask(in.n - i);
        const __m512i v = _mm512_loadu_si512(c + i);
        for (int k = 0; k < kColours; ++k)
            counts[k] += _mm_popcnt_u64(_mm512_mask_cmpeq_epi8_mask(m, v, _mm512_set1_epi8(static_cast<char>(k))));
    }
    std::int64_t total = 0;
    int pos = 0;
    for (;;) {
        total += kColours * std::exchange(counts[pos], 0);
        int next = -1;
        for (int k = 1; k < kColours; ++k)
            if (const int cc = (pos - k + kColours) % kColours; counts[cc] > 0) { next = cc; break; }
        if (next < 0) return total;
        total += step(pos, next);
        --counts[next];
        pos = next;
    }
}

}  // namespace day02
