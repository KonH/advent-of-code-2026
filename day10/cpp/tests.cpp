// Puzzle examples, runnable from the release binary via --self-test.
#include <cstdint>
#include <print>
#include <string_view>

#include "solution.hpp"

namespace day10 {

namespace {
constexpr std::string_view kExample = R"(###################
#@#...#@....#@....#
#.#.#.#.###.#.#####
#...#.#.#.#.#.#...#
#.#####.#.#.#.#.#.#
#....S#...#S#...#S#
###################

#########################
#@..#.#@....#@..#.#@....#
#.###.#.#####.#.#.#####.#
#.....#.#...#.#.#.#.#...#
#####.#.#.###.###.#.#.###
#....S#....S#....S#....S#
#########################

#########################
#@..#...#@....#.#@......#
#.#.#.#.#.#####.#.#.#####
#.#...#.#.#.....#.#.....#
#.#######.#.###.#.#####.#
#...#...#.#...#.#.#...#.#
#.#.#.###.###.#.#.###.#.#
#.#....S#.....#S#...#..S#
#########################
)";
}  // namespace

int runSelfTest() {
    int failures = 0;
    auto check = [&](std::string_view name, std::int64_t got, std::int64_t want) {
        if (got != want) {
            std::println("FAIL {}: got {}, want {}", name, got, want);
            ++failures;
        }
    };
    const auto regions = parse(kExample);
    check("region 1 example", regionCost(regions.at(0)), 28);
    check("region 2 example", regionCost(regions.at(1)), 36);
    check("region 3 example", regionCost(regions.at(2)), 48);
    check("part1 example", part1(regions), 48384);
    check("region 1 broadcast", broadcastCost(regions.at(0)), 21);
    check("region 2 broadcast", broadcastCost(regions.at(1)), 16);
    check("region 3 broadcast", broadcastCost(regions.at(2)), 34);
    check("part2 example", part2(regions), 21 * 16 * 34);
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day10
