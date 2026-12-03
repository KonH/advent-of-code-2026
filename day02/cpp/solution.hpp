#pragma once
#include <cstdint>
#include <string_view>
#include <vector>

namespace day02 {

// Repeating order of waypoint colours; red is at index 0.
inline constexpr std::string_view palette = "roygbv";

using Input = std::vector<std::uint8_t>;  // robot program as colour indexes into `palette`

Input parse(std::string_view text);
std::int64_t part1(const Input& program);
std::int64_t part2(const Input& program);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day02
