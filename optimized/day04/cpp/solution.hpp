#pragma once
#include <cstdint>
#include <string_view>
#include <vector>

namespace day04 {

// All barcodes as colour codes ('?' = 0, r o y g b v = 1..6) glued together without the line breaks (that glued
// string is exactly part 2's barcode); line i is codes[lineStart[i] .. lineStart[i + 1]). The code buffer has 128
// zero bytes of slack after the end so vector loads never leave it.
struct Input {
    std::vector<std::uint8_t> codes;
    std::vector<std::uint32_t> lineStart;
    std::size_t size = 0;  // number of codes (without the slack)
};

Input parse(std::string_view text);
std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);

// Shortest program length for one barcode given as codes (exposed for the tests).
int minPeriod(const std::uint8_t* codes, int n);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day04
