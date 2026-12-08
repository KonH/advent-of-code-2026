#pragma once
#include <cstdint>
#include <string>
#include <string_view>

namespace day__DD__ {

using Input = std::string_view;  // TODO: describe the parsed representation

Input parse(std::string_view text);
std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day__DD__
