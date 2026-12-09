// Puzzle examples (and a ragged / CRLF variant for the general parse path), runnable via --self-test.
#include <cstdint>
#include <print>
#include <string_view>

#include "solution.hpp"

namespace day09 {

namespace {
constexpr std::string_view kExample1 = "...#..\n......\nF...F.\nL..7..\n......\n...#..\n";
constexpr std::string_view kExample2 = "F-7\n|#|\nL-J\n";
constexpr std::string_view kExample3 = "..........\n.|.F..|...\n..|....-..\n...L.F-..J\nL...#...-.\n.....-...|\n..7#L..|..\n|.........\n..||..-.-.\n..........\n";
}  // namespace

int runSelfTest() {
    int failures = 0;
    auto check = [&](std::string_view name, std::int64_t got, std::int64_t want) {
        if (got != want) {
            std::println("FAIL {}: got {}, want {}", name, got, want);
            ++failures;
        }
    };
    check("part1 Example1", part1(parse(kExample1)), 290521);
    check("part2 Example1", part2(parse(kExample1)), 662985);
    check("part1 Example2", part1(parse(kExample2)), 50104);
    check("part2 Example2", part2(parse(kExample2)), 50104);
    check("part1 Example3", part1(parse(kExample3)), 1853455);
    check("part2 Example3", part2(parse(kExample3)), 2663193);
    check("part2 Example3 CRLF + ragged", part2(parse("..........\r\n.|.F..|...\r\n..|....-..\r\n...L.F-..J\r\nL...#...-.\r\n.....-...|\r\n..7#L..|..\r\n|.........\r\n..||..-.-.\r\n..........")), 2663193);
    check("part1 Example2 no final newline", part1(parse("F-7\n|#|\nL-J")), 50104);
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day09
