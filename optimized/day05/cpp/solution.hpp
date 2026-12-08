#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace day05 {

enum class Op : std::uint8_t { Append, Multiply, Divide, Replace, Octal, Backspace, ReplaceString };

// One microwave button, pre-digested for branch-light arithmetic:
//   Append A: v == 0 ? A : v * scale + A           (scale = 10^digits(A))
//   Multiply / Divide by A (division by multiplication with magic = ceil(2^40 / A), exact for v < 2^24)
//   Replace digit `from` by digit `to`: v + (to - from) * (sum of 10^i over the matching digit positions)
//   ReplaceString: general (multi-digit) replacement through the decimal string (not used by my input)
struct Button {
    Op op;
    std::int64_t a = 0, scale = 1;
    std::uint64_t magic = 0;
    int from = 0, to = 0;
    std::string fromStr{}, toStr{};
};

using Input = std::vector<Button>;

Input parse(std::string_view text);
std::int64_t press(const Button& b, std::int64_t v);  // general (any non-negative value)
std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);
std::size_t reachableCount(const Input& input, int presses);  // for the tests

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day05
