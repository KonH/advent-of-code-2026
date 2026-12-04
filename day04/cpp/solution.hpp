#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace day04 {

// One barcode per line: color letters r/o/y/g/b/v, '?' for an unreadable position.
using Input = std::vector<std::string>;

Input parse(std::string_view text);
bool fits(std::string_view code, std::size_t period);
std::size_t minPeriod(std::string_view code);
std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day04
