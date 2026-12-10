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
    for (std::size_t i = 0; i < regions.size(); ++i) {
        const std::int64_t want[] = {21, 16, 34}, want1[] = {28, 36, 48};
        check("SCS heuristic", broadcastCost(regions[i], false), want[i]);  // no exact tables: SCS pairs only
        check("general part 2", broadcastCostGeneric(regions[i]), want[i]);
        check("general part 1", regionCostGeneric(regions[i]), want1[i]);
    }
    // two robots in one maze: the general assignment DP (part 1)
    check("shared maze", regionCost(parse("#######\n#@.@.S#\n#S#####\n#######\n").at(0)), 1 + 2);
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day10
