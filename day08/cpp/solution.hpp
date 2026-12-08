#pragma once
#include <cstdint>
#include <string>
#include <string_view>

namespace day08 {

// The seed letters and the 1-based position / length of the password inside the extended string.
struct Input {
    std::string seed;
    std::int64_t start = 0;
    std::int64_t length = 0;
    bool operator==(const Input&) const = default;
};

// Part 2 moves the password start forward by 10^14 letters.
inline constexpr std::int64_t part2Offset = 100'000'000'000'000;

Input parse(std::string_view text);
std::string part1(const Input& input);
std::string part2(const Input& input);

// Letter at 1-based `position` of the extended string, resolved without building the string.
char letterAt(std::string_view seed, std::int64_t position);
// The `length` letters starting at 1-based `start`.
std::string password(std::string_view seed, std::int64_t start, std::int64_t length);
// The extended string after `steps` steps (brute force, for the self-test).
std::string extend(std::string seed, int steps);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day08
