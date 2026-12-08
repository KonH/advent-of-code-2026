#pragma once
#include <cstdint>
#include <string>
#include <string_view>

namespace day08 {

struct Input {
    std::string seed;
    std::int64_t start = 0;
    std::int64_t length = 0;
};

inline constexpr std::int64_t part2Offset = 100'000'000'000'000;

Input parse(std::string_view text);
std::string part1(const Input& input);
std::string part2(const Input& input);

// The `length` letters starting at 1-based `start` of the extended string (range lookup).
std::string password(std::string_view seed, std::int64_t start, std::int64_t length);
// The extended string after `steps` steps (brute force, for the self-test).
std::string extend(std::string seed, int steps);

int runSelfTest();

}  // namespace day08
