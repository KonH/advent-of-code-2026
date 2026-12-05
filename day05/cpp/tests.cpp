// Puzzle examples, runnable from the release binary via --self-test.
#include <cstdint>
#include <print>
#include <string_view>

#include "solution.hpp"

namespace day05 {

namespace {
constexpr std::string_view example = "[9] [*9] [/2] [1->9] [oct] [bksp]\n";
}

int runSelfTest() {
    int failures = 0;
    auto check = [&](std::string_view name, std::int64_t got, std::int64_t want) {
        if (got != want) {
            std::println("FAIL {}: got {}, want {}", name, got, want);
            ++failures;
        }
    };
    const auto one = [](std::string_view s) { return parse(s).front(); };
    check("append to 0", one("[3]").press(0), 3);
    check("append", one("[3]").press(3), 33);
    check("multiply", one("[*11]").press(123), 1353);
    check("divide", one("[/7]").press(118), 16);
    check("replace", one("[1->8]").press(101), 808);
    check("replace 0", one("[0->8]").press(0), 8);
    check("octal", one("[oct]").press(123), 173);
    check("backspace", one("[bksp]").press(26), 2);
    const auto input = parse(example);
    check("example reachable count", static_cast<std::int64_t>(reachable(input, 3).size()), 22);
    check("part1 example", part1(input), 4268);
    check("part2 example", part2(input), 35332647);
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day05
