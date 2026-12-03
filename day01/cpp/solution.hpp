#pragma once
#include <cstdint>
#include <string_view>
#include <vector>

namespace day01 {

using Input = std::vector<int>;  // container IDs in file order

Input parse(std::string_view text);
std::int64_t part1(const Input& ids);
std::int64_t part2(const Input& ids);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day01
