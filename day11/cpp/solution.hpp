#pragma once
#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>

namespace day11 {

enum class Cond : std::uint8_t { Always, Less, Greater };

/// One instruction: `acc = acc + X` or `acc = X - acc`, run only if the condition holds.
struct Instruction {
    std::int64_t x = 0;
    std::int64_t y = 0;
    bool reflect = false;
    Cond cond = Cond::Always;

    [[nodiscard]] constexpr bool applies(std::int64_t acc) const noexcept {
        switch (cond) {
            case Cond::Less: return acc < y;
            case Cond::Greater: return acc > y;
            case Cond::Always: return true;
        }
        return true;
    }

    [[nodiscard]] constexpr std::int64_t apply(std::int64_t acc) const noexcept {
        return reflect ? x - acc : acc + x;
    }
};

using Input = std::vector<Instruction>;

/// Closed integer interval [lo, hi]; NegInf / PosInf stand for unbounded ends.
struct Interval {
    std::int64_t lo = 0;
    std::int64_t hi = 0;
    auto operator<=>(const Interval&) const = default;
};

inline constexpr std::int64_t kItem = 2026;
inline constexpr std::int64_t kNegInf = std::numeric_limits<std::int64_t>::min() / 4;
inline constexpr std::int64_t kPosInf = std::numeric_limits<std::int64_t>::max() / 4;

Input parse(std::string_view text);
std::int64_t run(const Input& program, std::int64_t acc);
std::int64_t part1(const Input& input);
std::vector<Interval> preimages(const Input& program, std::int64_t target);
std::int64_t part2(const Input& input);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day11
