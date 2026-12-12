// Puzzle examples, runnable from the release binary via --self-test, plus a randomised comparison of the contracted
// graph + reused shortest-path trees against the plain baseline algorithm (solveReference).
#include <cstdint>
#include <print>
#include <random>
#include <string>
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

// random workshop: R room types of size n, doorways open, the rest floor with probability p
std::string randomInput(std::mt19937& rng, int R, int n, double p) {
    const std::string alphabet = "TabcdefgXYZ";
    std::string out;
    std::uniform_int_distribution<int> pick(0, R - 1);
    std::bernoulli_distribution floor(p);
    const int m = n / 2;
    for (int r = 0; r < R; ++r) {
        out += "Room \"";
        out += alphabet[r];
        out += "\":\n\n";
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) out += alphabet[pick(rng)];
            out += '\n';
        }
        out += '\n';
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                const bool door = (i == 0 || i == n - 1) ? j == m : (j == 0 || j == n - 1) ? i == m : false;
                const bool border = i == 0 || i == n - 1 || j == 0 || j == n - 1;
                out += door || (!border && floor(rng)) ? '.' : '#';
            }
            out += '\n';
        }
        out += "\n\n";
    }
    return out;
}

}  // namespace

int runSelfTest() {
    int failures = 0;
    auto check = [&](std::string_view name, std::int64_t got, std::int64_t want) {
        if (got != want) {
            std::println("FAIL {}: got {}, want {}", name, got, want);
            ++failures;
        }
    };
    const auto rooms = parse(kExample);
    check("no expansion (25x25)", solve(rooms, 0), 40);
    // 125x125, 625x625, 3125x3125: values checked by a plain BFS in the baseline Go tests
    check("1 expansion", solve(rooms, 1), 222);
    check("2 expansions", solve(rooms, 2), 1168);
    check("3 expansions", solve(rooms, 3), 6006);
    check("part1 example", part1(rooms), 19472200);
    check("reference part1 example", solveReference(rooms, kExpansions), 19472200);
    std::mt19937 rng(12);
    for (int trial = 0; trial < 300; ++trial) {
        const int R = 1 + trial % 5, n = 3 + 2 * (trial % 4);
        const auto input = parse(randomInput(rng, R, n, 0.45 + 0.08 * (trial % 7)));
        const int maxLevel = n <= 5 ? 8 : 4;
        for (int k = 0; k <= maxLevel; ++k)
            check("random trial " + std::to_string(trial) + " level " + std::to_string(k), solve(input, k),
                  solveReference(input, k));
    }
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day12
