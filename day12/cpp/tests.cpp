// Puzzle examples, runnable from the release binary via --self-test.
#include <cstdint>
#include <print>
#include <string_view>

#include "solution.hpp"

namespace day12 {

namespace {
constexpr std::string_view kExample = R"(Room "T":

92tt9
2929t
TTt2T
ttt29
99t9t

##.##
##..#
..#..
#...#
##.##


Room "t":

t9tt9
9t2tt
t9t9t
tt22t
9tt29

##.##
##..#
..#..
#..##
##.##


Room "9":

92229
ttt9t
t2ttt
t9t29
9tt9t

##.##
###.#
..#..
#.###
##.##


Room "2":

92299
222t2
222t2
9t222
29229

##.##
#..##
..#..
##..#
##.##
)";
}

int runSelfTest() {
    int failures = 0;
    auto check = [&](std::string_view name, std::int64_t got, std::int64_t want) {
        if (got != want) {
            std::println("FAIL {}: got {}, want {}", name, got, want);
            ++failures;
        }
    };
    const auto rooms = parse(kExample);
    check("T mundane left -> right", mundaneDistances(rooms.at('T').walls)[Left][Right], 6);
    check("no expansion (25x25)", solve(rooms, 0), 40);
    // 125x125, 625x625, 3125x3125: values checked by a plain BFS in the Go tests
    check("1 expansion", solve(rooms, 1), 222);
    check("2 expansions", solve(rooms, 2), 1168);
    check("3 expansions", solve(rooms, 3), 6006);
    check("part1 example", part1(rooms), 19472200);
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day12
