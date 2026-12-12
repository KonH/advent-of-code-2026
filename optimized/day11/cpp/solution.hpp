#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace day11 {

// One instruction: acc = acc + X (reflect = false) or acc = X - acc (reflect = true), executed only when the
// condition holds (cond 0: always, 1: acc < Y, 2: acc > Y).
struct Instruction {
    std::int64_t x = 0, y = 0;
    std::uint8_t reflect = 0, cond = 0;
};

// The parsed program plus fused backward steps for part 2: consecutive unconditional instructions are composed
// (in reverse execution order) into one shift v -> v + a or one reflection v -> c - v.
struct Step {
    std::int64_t a = 0;      // shift amount (unconditional) / X (conditional)
    std::int64_t b = 0;      // Y (conditional)
    std::uint8_t reflect = 0, cond = 0;
};

struct Input {
    std::vector<Instruction> program;
    std::vector<Step> backward;  // fused backward steps, last instruction first; empty if parsing failed
    bool ok = false;
};

// Closed interval; +-2^62 stand for unbounded ends.
struct Interval {
    std::int64_t lo, hi;
};

inline constexpr std::int64_t kItem = 2026;

Input parse(std::string_view text);
std::int64_t run(const Input& input, std::int64_t acc);
std::vector<Interval> preimages(const Input& input, std::int64_t target);
std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day11
