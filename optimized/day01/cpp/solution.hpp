#pragma once
#include <cstdint>
#include <string_view>
#include <vector>

namespace day01 {

// The parsed input is already the answer's raw material: a dense histogram, counts[id] = occurrences of id.
// (Puzzle IDs are small non-negative integers; the table grows if a larger ID shows up.)
struct Input {
    std::vector<std::uint32_t> counts;  // size is a multiple of 16 (SIMD scans), zero-padded
};

Input parse(std::string_view text);
std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);

int runSelfTest();

}  // namespace day01
