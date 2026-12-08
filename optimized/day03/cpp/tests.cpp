// Puzzle examples, runnable from the release binary via --self-test.
#include <algorithm>
#include <cstdint>
#include <print>
#include <string>
#include <string_view>

#include "solution.hpp"

namespace day03 {

int runSelfTest() {
    int failures = 0;
    auto check = [&](std::string_view name, std::int64_t got, std::int64_t want) {
        if (got != want) {
            std::println("FAIL {}: got {}, want {}", name, got, want);
            ++failures;
        }
    };
    // Small maps from the puzzle statement (rows joined with '/') and their square counts.
    struct Case {
        std::string_view map;
        std::int64_t squares;
    };
    constexpr Case part1Examples[] = {
        {"#...#/...../...../...../#...#", 1},
        {".#..#/...../...../.#..#/.....", 1},
        {"...../...../.##../.##../.....", 1},
        {"#.###/.##.#/##.##/.#.#./.##.#", 1},
        {"#..#/.##./.##./#..#", 2},
        {"#...#/...../..#.#/...../#.#.#", 2},
        {"#...#../......./..#...#/......./#...#../......./..#...#", 2},
        {".##../.##.#/...../#.##./..##.", 2},
        {"#.#.#/...../#.#.#/...../#.#.#", 5},
        {"#####/#####/#####/#####/#####", 30},
    };
    constexpr Case part2Examples[] = {
        {"#...#/...../...../...../#...#", 1},
        {".#.../....#/...../#..../...#.", 1},
        {"..#../...../#...#/...../..#..", 1},
        {"....#../......./#....../......./......#/......./..#....", 1},
        {"#..#..#/......./......./#..#..#/......./......./#..#..#", 6},
        {"..#..../....#../.#....#/...#.../#....#./..#..../....#..", 6},
        {"#.###/.##.#/##.##/.#.#./.##.#", 5},
        {"#######/#######/#######/#######/#######/#######/#######", 196},
    };
    for (auto [map, squares] : part1Examples) {
        std::string text(map);
        std::ranges::replace(text, '/', '\n');
        check(map, part1(parse(text)), squares);
    }
    for (auto [map, squares] : part2Examples) {
        std::string text(map);
        std::ranges::replace(text, '/', '\n');
        check(map, part2(parse(text)), squares);
    }
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day03
