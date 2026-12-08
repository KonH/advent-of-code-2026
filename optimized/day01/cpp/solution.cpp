// Day 1, optimized: fuse parsing and counting into one pass that fills a dense histogram, then pick the three
// most / least frequent IDs with a vectorised scan that only falls back to scalar code when a candidate can enter
// the current top three.
#include "solution.hpp"

#include <immintrin.h>

#include <algorithm>
#include <array>
#include <stdexcept>

namespace day01 {

namespace {

void bump(Input& in, std::uint32_t v) {
    if (v >= in.counts.size()) in.counts.resize(std::max<std::size_t>((v | 15) + 1, 2 * in.counts.size()), 0);
    ++in.counts[v];
}

// General parser: any whitespace-separated non-negative integers.
void parseGeneric(std::string_view text, Input& in) {
    const char* p = text.data();
    const char* end = p + text.size();
    while (p < end) {
        unsigned d = static_cast<unsigned char>(*p) - '0';
        if (d > 9) {
            if (*p != ' ' && *p != '\n' && *p != '\r' && *p != '\t') throw std::runtime_error("bad input");
            ++p;
            continue;
        }
        std::uint32_t v = d;
        while (++p < end && (d = static_cast<unsigned char>(*p) - '0') <= 9) v = v * 10 + d;
        bump(in, v);
    }
}

// Fast path for the real input format: one 3-digit ID per line, i.e. a sequence of 4-byte records "ddd\n".
// 8 records (32 bytes) are validated and converted per AVX2 step; returns false if the text has another shape.
bool parseFixed3(std::string_view text, Input& in) {
    const std::size_t n = text.size();
    if (n % 4 != 0) return false;
    const auto* s = reinterpret_cast<const std::uint8_t*>(text.data());
    std::uint32_t* counts = in.counts.data();  // 1024 entries cover every 3-digit value
    const __m256i zero = _mm256_set1_epi8('0');
    const __m256i nlPos = _mm256_set1_epi32(static_cast<int>(0xFF000000u));        // byte 3 of every record
    const __m256i expect = _mm256_set1_epi32(static_cast<int>(0x0A000000u));       // ... must be '\n'
    const __m256i weights = _mm256_set1_epi32(0x00010A64);                          // 100, 10, 1, 0
    std::size_t i = 0;
    for (; i + 32 <= n; i += 32) {
        __m256i v = _mm256_loadu_si256(reinterpret_cast<const __m256i*>(s + i));
        __m256i digits = _mm256_andnot_si256(nlPos, _mm256_sub_epi8(v, zero));   // newline lanes -> 0
        // validation: newline bytes in place, all other bytes are '0'..'9'
        __m256i badNl = _mm256_xor_si256(_mm256_and_si256(v, nlPos), expect);
        __m256i tooBig = _mm256_subs_epu8(digits, _mm256_set1_epi8(9));          // > 0 iff byte - '0' > 9 (unsigned)
        if (!_mm256_testz_si256(_mm256_or_si256(badNl, tooBig), _mm256_or_si256(badNl, tooBig))) return false;
        __m256i pairs = _mm256_maddubs_epi16(digits, weights);                   // d0*100 + d1*10, d2*1 + 0
        __m256i vals = _mm256_madd_epi16(pairs, _mm256_set1_epi16(1));           // one 32-bit value per record
        alignas(32) std::array<std::uint32_t, 8> out;
        _mm256_store_si256(reinterpret_cast<__m256i*>(out.data()), vals);
        for (std::uint32_t x : out) ++counts[x];
    }
    for (; i < n; i += 4) {
        if (s[i + 3] != '\n') return false;
        unsigned a = s[i] - '0', b = s[i + 1] - '0', c = s[i + 2] - '0';
        if (a > 9 || b > 9 || c > 9) return false;
        ++counts[a * 100 + b * 10 + c];
    }
    return true;
}

}  // namespace

Input parse(std::string_view text) {
    Input in;
    in.counts.assign(1024, 0);
    if (!parseFixed3(text, in)) {
        in.counts.assign(1024, 0);
        parseGeneric(text, in);
    }
    return in;
}

// Three IDs with the highest count (ties: smaller ID first). Scanning IDs in increasing order, a later ID only
// enters the top three with a strictly larger count than the current third, so 16 counts are tested at once and
// scalar insertion happens only for the rare hits.
std::int64_t part1(const Input& in) {
    const std::uint32_t* c = in.counts.data();
    const std::size_t n = in.counts.size();
    std::array<std::uint32_t, 3> cnt{0, 0, 0}, id{0, 0, 0};
    for (std::size_t base = 0; base < n; base += 16) {
        __m512i v = _mm512_loadu_si512(c + base);
        __mmask16 hit = _mm512_cmpgt_epu32_mask(v, _mm512_set1_epi32(static_cast<int>(cnt[2])));
        while (hit) {
            unsigned k = static_cast<unsigned>(__builtin_ctz(hit));
            hit &= hit - 1;
            std::uint32_t x = c[base + k];
            if (x <= cnt[2]) continue;
            std::uint32_t i = static_cast<std::uint32_t>(base + k);
            if (x > cnt[0]) { cnt = {x, cnt[0], cnt[1]}; id = {i, id[0], id[1]}; }
            else if (x > cnt[1]) { cnt = {cnt[0], x, cnt[1]}; id = {id[0], i, id[1]}; }
            else { cnt[2] = x; id[2] = i; }
            hit &= _mm512_cmpgt_epu32_mask(v, _mm512_set1_epi32(static_cast<int>(cnt[2])));
        }
    }
    return std::int64_t{id[0]} * id[1] * id[2];
}

// Three IDs with the lowest non-zero count (ties: smaller ID first): candidates satisfy 0 < count < third.
std::int64_t part2(const Input& in) {
    const std::uint32_t* c = in.counts.data();
    const std::size_t n = in.counts.size();
    constexpr std::uint32_t inf = 0xFFFFFFFFu;
    std::array<std::uint32_t, 3> cnt{inf, inf, inf}, id{0, 0, 0};
    for (std::size_t base = 0; base < n; base += 16) {
        __m512i v = _mm512_loadu_si512(c + base);
        // (count - 1) < third - 1  <=>  0 < count < third   (unsigned wrap-around turns count 0 into a huge value)
        __m512i m1 = _mm512_sub_epi32(v, _mm512_set1_epi32(1));
        __mmask16 hit = _mm512_cmplt_epu32_mask(m1, _mm512_set1_epi32(static_cast<int>(cnt[2] - 1)));
        while (hit) {
            unsigned k = static_cast<unsigned>(__builtin_ctz(hit));
            hit &= hit - 1;
            std::uint32_t x = c[base + k];
            if (x - 1 >= cnt[2] - 1) continue;
            std::uint32_t i = static_cast<std::uint32_t>(base + k);
            if (x < cnt[0]) { cnt = {x, cnt[0], cnt[1]}; id = {i, id[0], id[1]}; }
            else if (x < cnt[1]) { cnt = {cnt[0], x, cnt[1]}; id = {id[0], i, id[1]}; }
            else { cnt[2] = x; id[2] = i; }
            hit &= _mm512_cmplt_epu32_mask(m1, _mm512_set1_epi32(static_cast<int>(cnt[2] - 1)));
        }
    }
    return std::int64_t{id[0]} * id[1] * id[2];
}

}  // namespace day01
