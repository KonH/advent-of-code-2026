#pragma once
#include <cstdint>
#include <string_view>
#include <vector>

namespace day03 {

// Maps up to kMaxSide x kMaxSide. Every bit set is a flat run of bytes (kStride per set, zero-padded) so that any
// 64-bit window can be read with one unaligned load.
inline constexpr int kMaxSide = 255;
inline constexpr int kStride = 80;  // bytes per bit set: 256 bits + room for a window that starts near the end

struct Input {
    int width = 0, height = 0;
    std::vector<std::uint8_t> rows;   // rows[r]:  bit c = tree at (c, r)
    std::vector<std::uint8_t> cols;   // cols[c]:  bit r = tree at (c, r)
    std::vector<std::uint8_t> diags;  // diags[c - r + height - 1]: bit r = tree at (c, r)
    std::vector<std::uint16_t> trees; // tree positions, (r << 8) | c
};

Input parse(std::string_view text);
std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day03
