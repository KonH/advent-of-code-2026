#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace day09 {

// Grid with a one-tile obstruction border, flat row-major (stride = width + 2).
// code: kObst for '#' and the border, kDamaged for '.', otherwise the port mask (bit 0 N, 1 E, 2 S, 3 W).
inline constexpr std::uint8_t kObst = 0x80;
inline constexpr std::uint8_t kDamaged = 0x00;

struct Input {
    int height = 0, width = 0, stride = 0;
    std::vector<std::uint8_t> code;
};

Input parse(std::string_view text);
std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day09
