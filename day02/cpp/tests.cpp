// Puzzle examples, runnable from the release binary via --self-test.
#include <cstdint>
#include <initializer_list>
#include <print>
#include <string_view>

#include "solution.hpp"

namespace day02 {

int runSelfTest() {
    int failures = 0;
    auto check = [&](std::string_view name, std::int64_t got, std::int64_t want) {
        if (got != want) {
            std::println("FAIL {}: got {}, want {}", name, got, want);
            ++failures;
        }
    };
    struct Case {
        std::string_view program;
        std::int64_t want;
    };
    for (auto [program, want] : {Case{"obbvb", 16}, Case{"roygbv", 11}, Case{"vbgyor", 30}, Case{"vvvvvv", 35}})
        check(program, part1(parse(program)), want);
    for (auto [program, want] :
         {Case{"rybryb", 32}, Case{"vrvbvg", 33}, Case{"groovyyoyo", 55}, Case{"roygbvroygbvroygbv", 103}})
        check(program, part2(parse(program)), want);
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day02
