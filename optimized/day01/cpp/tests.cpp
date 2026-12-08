// Puzzle examples, runnable from the release binary via --self-test.
#include <cstdint>
#include <print>
#include <string_view>

#include "solution.hpp"

namespace day01 {

int runSelfTest() {
    int failures = 0;
    auto check = [&](std::string_view name, std::int64_t got, std::int64_t want) {
        if (got != want) {
            std::println("FAIL {}: got {}, want {}", name, got, want);
            ++failures;
        }
    };
    constexpr std::string_view example =
        "57\n57\n55\n57\n76\n78\n57\n45\n43\n78\n43\n76\n43\n78\n57\n45\n57\n76\n43\n43\n76\n";
    check("part1 example", part1(parse(example)), 186276);
    check("part2 example", part2(parse(example)), 193050);
    // the generic parser (other layouts, multi-digit and large IDs)
    check("part1 one line", part1(parse("57 57 55 57 76 78 57 45 43 78 43 76 43 78 57 45 57 76 43 43 76")), 186276);
    check("part2 large ids", part2(parse("5000 5000 70000 70000 70000 3 3 3 3 9 9")), 9LL * 5000 * 70000);
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day01
