// Puzzle examples, runnable from the release binary via --self-test.
#include <cstdint>
#include <initializer_list>
#include <string>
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
    for (auto [program, want] : {Case{"obbvb", 16}, Case{"roygbv", 11}, Case{"vbgyor", 30}, Case{"vvvvvv", 35},
                                 Case{"obbvb\n", 16}, Case{"ob b\nvb", 16}})
        check(program, part1(parse(program)), want);
    for (auto [program, want] :
         {Case{"rybryb", 32}, Case{"vrvbvg", 33}, Case{"groovyyoyo", 55}, Case{"roygbvroygbvroygbv", 103}})
        check(program, part2(parse(program)), want);
    // long program (several 64-byte vectors + tail) against a scalar reference
    std::string longProgram;
    std::int64_t want1 = 0;
    for (int i = 0, prev = 0; i < 1000; ++i) {
        const int c = (i * 7 + i / 3) % 6;
        longProgram += palette[c];
        want1 += (c - prev + 6) % 6 == 0 ? 6 : (c - prev + 6) % 6;
        prev = c;
    }
    check("long program", part1(parse(longProgram + "\n")), want1);
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day02
