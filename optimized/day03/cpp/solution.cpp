// Day 3, optimized: instead of sweeping every edge vector over every row (baseline), fix one corner on a tree.
// A square with corner p = (x, y) and edge vector (dx, dy), dx >= 1, dy >= 0, has the other corners
//   q  = (x + dx,      y + dy)        -> row  y + dy,          at column x + dx
//   c3 = (x + dx - dy, y + dx + dy)   -> diagonal col - row = x - y - 2dy (independent of dx!), at row y + dy + dx
//   c4 = (x - dy,      y + dx)        -> column x - dy,         at row y + dx
// so for a fixed tree and dy, all dx are tested at once: take the row, column and diagonal bit sets starting just
// after the tree (bit dx - 1 <-> edge length dx), AND them and count the bits. Bit windows are read with unaligned
// 64-bit loads (56 usable bits per load), so a (tree, dy) pair costs 1-3 loads per set.
#include "solution.hpp"

#include <immintrin.h>

#include <algorithm>
#include <bit>
#include <cstring>
#include <stdexcept>

namespace day03 {

namespace {

void setBit(std::uint8_t* set, int i) { set[i >> 3] |= static_cast<std::uint8_t>(1u << (i & 7)); }

std::uint64_t window(const std::uint8_t* set, int bit) {  // bits [bit, bit + 56) in the low bits
    std::uint64_t w;
    std::memcpy(&w, set + (bit >> 3), 8);
    return w >> (bit & 7);
}

constexpr std::uint64_t kLow56 = (std::uint64_t{1} << 56) - 1;

// Number of dx in [1, len] whose three remaining corners are trees; windows start at the bit for dx = 1.
// Two 56-bit chunks are always evaluated (the second one masked to zero width when len <= 56), which keeps the
// hot loop free of data-dependent branches; only edges longer than 112 need a third chunk.
inline int countRun(const std::uint8_t* a, int sa, const std::uint8_t* b, int sb, const std::uint8_t* c, int sc,
                    int len) {
    const std::uint64_t m0 = window(a, sa) & window(b, sb) & window(c, sc);
    const std::uint64_t m1 = window(a, sa + 56) & window(b, sb + 56) & window(c, sc + 56);
    int n = std::popcount(_bzhi_u64(m0, static_cast<unsigned>(std::min(56, len)))) +
            std::popcount(_bzhi_u64(m1, static_cast<unsigned>(std::clamp(len - 56, 0, 56))));
    for (int k = 112; k < len; k += 56) {
        const std::uint64_t m = window(a, sa + k) & window(b, sb + k) & window(c, sc + k);
        n += std::popcount(_bzhi_u64(m, static_cast<unsigned>(std::min(56, len - k))));
    }
    return n;
}

}  // namespace

Input parse(std::string_view text) {
    Input in;
    // lines (CR/LF tolerant), possibly of different lengths
    std::vector<std::string_view> lines;
    for (std::size_t pos = 0; pos < text.size();) {
        std::size_t end = text.find('\n', pos);
        if (end == std::string_view::npos) end = text.size();
        std::string_view line = text.substr(pos, end - pos);
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (!line.empty()) lines.push_back(line);
        pos = end + 1;
    }
    in.height = static_cast<int>(lines.size());
    for (auto l : lines) in.width = std::max(in.width, static_cast<int>(l.size()));
    if (in.width > kMaxSide || in.height > kMaxSide) throw std::length_error("map larger than kMaxSide");
    in.rows.assign(static_cast<std::size_t>(in.height) * kStride, 0);
    in.cols.assign(static_cast<std::size_t>(in.width) * kStride, 0);
    in.diags.assign(static_cast<std::size_t>(in.width + in.height) * kStride, 0);
    in.trees.reserve(2048);
    const __m512i hash = _mm512_set1_epi8('#');
    for (int r = 0; r < in.height; ++r) {
        const char* s = lines[r].data();
        const int len = static_cast<int>(lines[r].size());
        for (int c0 = 0; c0 < len; c0 += 64) {  // 64 cells per compare; the mask is the row bit set itself
            const __mmask64 lanes = len - c0 >= 64 ? ~__mmask64{0} : (__mmask64{1} << (len - c0)) - 1;
            std::uint64_t m = _mm512_mask_cmpeq_epi8_mask(lanes, _mm512_maskz_loadu_epi8(lanes, s + c0), hash);
            std::memcpy(&in.rows[static_cast<std::size_t>(r) * kStride + c0 / 8], &m, 8);
            for (; m; m &= m - 1) {
                const int c = c0 + std::countr_zero(m);
                in.trees.push_back(static_cast<std::uint16_t>(r << 8 | c));
                setBit(&in.cols[static_cast<std::size_t>(c) * kStride], r);
                setBit(&in.diags[static_cast<std::size_t>(c - r + in.height - 1) * kStride], r);
            }
        }
    }
    return in;
}

// Grid-aligned squares: dy = 0, corners (x+s, y), (x+s, y+s) on diagonal x - y, (x, y+s).
std::int64_t part1(const Input& in) {
    std::int64_t total = 0;
    for (const std::uint16_t t : in.trees) {
        const int x = t & 0xFF, y = t >> 8;
        const int len = std::min(in.width - 1 - x, in.height - 1 - y);
        if (len <= 0) continue;
        total += countRun(&in.rows[static_cast<std::size_t>(y) * kStride], x + 1,
                          &in.cols[static_cast<std::size_t>(x) * kStride], y + 1,
                          &in.diags[static_cast<std::size_t>(x - y + in.height - 1) * kStride], y + 1, len);
    }
    return total;
}

// Squares at any rotation: every tree as the corner whose outgoing edge vector has dx >= 1, dy >= 0.
std::int64_t part2(const Input& in) {
    std::int64_t total = 0;
    const int w = in.width, h = in.height;
    for (const std::uint16_t t : in.trees) {
        const int x = t & 0xFF, y = t >> 8;
        // dy <= x (column x - dy exists); the diagonal x - y - 2dy must exist; dx >= 1 must fit below row y + dy
        const int dyMax = std::min({x, h - 2 - y, (x - y + h - 1) / 2});
        if (x >= w - 1) continue;  // no room for dx >= 1
        for (int dy = 0; dy <= dyMax; ++dy) {
            const int len = std::min(w - 1 - x, h - 1 - y - dy);  // >= 1 because dy <= h - 2 - y
            total += countRun(&in.rows[static_cast<std::size_t>(y + dy) * kStride], x + 1,
                              &in.cols[static_cast<std::size_t>(x - dy) * kStride], y + 1,
                              &in.diags[static_cast<std::size_t>(x - y - 2 * dy + h - 1) * kStride], y + dy + 1, len);
        }
    }
    return total;
}

}  // namespace day03
