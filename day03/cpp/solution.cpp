#include "solution.hpp"

#include <algorithm>
#include <ranges>
#include <stdexcept>

namespace day03 {

Input parse(std::string_view text) {
    Forest forest;
    for (auto part : text | std::views::split('\n')) {
        std::string_view line(part.begin(), part.end());
        if (!line.empty() && line.back() == '\r') line.remove_suffix(1);
        if (line.empty()) continue;
        if (line.size() > kMaxWidth) throw std::length_error("map wider than kMaxWidth");
        Row row;
        for (std::size_t c = 0; c < line.size(); ++c) row[c] = line[c] == '#';
        forest.rows.push_back(row);
        forest.width = std::max(forest.width, line.size());
    }
    return forest;
}

namespace {

// Shifts a row so that bit c of the result is column c+k of the original (k may be negative).
Row shifted(const Row& row, long k) { return k >= 0 ? row >> k : row << -k; }

// Squares with corners p, p+(dx,dy), p+(dx-dy,dx+dy), p+(-dy,dx) in (column,row) coordinates, for every tree p.
// With dx >= 1 and dy >= 0 every lattice square has exactly one such edge vector. For a base row r the four
// corner rows are fixed, so all columns are tested at once with std::bitset ANDs and count().
std::int64_t squares(const Forest& forest, long dx, long dy) {
    const auto& rows = forest.rows;
    const auto h = static_cast<long>(rows.size());
    std::int64_t n = 0;
    for (long r = 0; r + dx + dy < h; ++r) {
        const Row all = rows[r] & shifted(rows[r + dy], dx) & shifted(rows[r + dx + dy], dx - dy) &
                        shifted(rows[r + dx], -dy);
        n += static_cast<std::int64_t>(all.count());
    }
    return n;
}

long sizeLimit(const Forest& forest) {  // a square spans dx+dy rows and dx+dy columns
    return static_cast<long>(std::min(forest.rows.size(), forest.width)) - 1;
}

}  // namespace

// Grid-aligned squares: edge vectors (s, 0).
std::int64_t part1(const Input& forest) {
    std::int64_t total = 0;
    for (long s = 1; s <= sizeLimit(forest); ++s) total += squares(forest, s, 0);
    return total;
}

// Squares at any rotation: every edge vector (dx >= 1, dy >= 0) that fits into the map.
std::int64_t part2(const Input& forest) {
    const long limit = sizeLimit(forest);
    std::int64_t total = 0;
    for (long dx = 1; dx <= limit; ++dx)
        for (long dy = 0; dx + dy <= limit; ++dy) total += squares(forest, dx, dy);
    return total;
}

}  // namespace day03
