#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace day05 {

enum class Op { Append, Multiply, Divide, Replace, Octal, Backspace };

// One microwave button. `a` is the operand (and `scale` = 10^digits(a) for Append);
// `from`/`to` are the digit strings of a replace button.
struct Button {
    Op op;
    std::int64_t a = 0;
    std::int64_t scale = 1;
    std::string from{}, to{};

    std::int64_t press(std::int64_t v) const;
};

using Input = std::vector<Button>;  // the buttons, in input order

Input parse(std::string_view text);
std::unordered_set<std::int64_t> reachable(const Input& buttons, int presses);
// The screen shows at most four digits; a press that would exceed them does nothing.
inline constexpr std::int64_t screenLimit = 9999;
std::vector<bool> reachableOnScreen(const Input& buttons);
std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day05
