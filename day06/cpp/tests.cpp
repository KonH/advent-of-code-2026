// Puzzle examples, runnable from the release binary via --self-test.
#include <array>
#include <cstdint>
#include <print>
#include <string_view>

#include "solution.hpp"

namespace day06 {

namespace {
constexpr std::string_view example = "7-8\n6-9,8\n1-4,6\n5-7,6,2\n9-2,4\n3-1\n8-3\n";
}

int runSelfTest() {
    int failures = 0;
    auto check = [&](std::string_view name, std::int64_t got, std::int64_t want) {
        if (got != want) {
            std::println("FAIL {}: got {}, want {}", name, got, want);
            ++failures;
        }
    };
    const auto input = parse(example);
    check("example lights", static_cast<std::int64_t>(input.ids.size()), 9);
    check("part1 example", part1(input), 6);
    auto checkPoint = [&](std::string_view name, Point got, Point want) {
        if (got != want) {
            std::println("FAIL {}: got {},{}, want {},{}", name, got.x, got.y, want.x, want.y);
            ++failures;
        }
    };
    constexpr std::array<Anchor, 3> exampleAnchors{{{1, 11, 20}, {2, 10, 22}, {3, 12, 20}}};
    checkPoint("part2 example", place(input, exampleAnchors, 7), {12, 22});
    constexpr std::array<Anchor, 3> spaced{{{1, 22, 40}, {2, 20, 44}, {3, 24, 40}}};
    checkPoint("part2 example, spacing 2", place(input, spaced, 7), {24, 44});
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day06
