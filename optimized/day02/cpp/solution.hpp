#pragma once
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>

namespace day02 {

// Repeating order of waypoint colours; red is at index 0.
inline constexpr std::string_view palette = "roygbv";

// Robot program as colour indexes 0..5. codes[0] is a sentinel 0 (the robot starts on red), the program occupies
// codes[1..n]; the buffer has 64 bytes of slack so every 64-byte vector load stays inside it (lanes past n are
// masked out by the consumers).
struct Input {
    std::unique_ptr<std::uint8_t[]> codes;
    std::size_t n = 0;
};

Input parse(std::string_view text);
std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day02
