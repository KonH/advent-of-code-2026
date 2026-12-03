#pragma once
#include <bitset>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

namespace day03 {

inline constexpr std::size_t kMaxWidth = 192;  // 3 machine words; real inputs are 141 columns wide
using Row = std::bitset<kMaxWidth>;           // bit c set = tree at column c

struct Forest {
    std::vector<Row> rows;
    std::size_t width = 0;
};
using Input = Forest;

Input parse(std::string_view text);
std::int64_t part1(const Input& forest);
std::int64_t part2(const Input& forest);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day03
