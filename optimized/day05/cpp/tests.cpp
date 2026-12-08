// Puzzle examples, runnable from the release binary via --self-test.
#include <cstdint>
#include <print>
#include <string_view>
#include <vector>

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
    auto pressOn = [](const Button& b, std::int64_t v) { return press(b, v); };
    check("append to 0", pressOn(one("[3]"), 0), 3);
    check("append", pressOn(one("[3]"), 3), 33);
    check("multiply", pressOn(one("[*11]"), 123), 1353);
    check("divide", pressOn(one("[/7]"), 118), 16);
    check("replace", pressOn(one("[1->8]"), 101), 808);
    check("replace 0", pressOn(one("[0->8]"), 0), 8);
    check("octal", pressOn(one("[oct]"), 123), 173);
    check("backspace", pressOn(one("[bksp]"), 26), 2);
    const auto input = parse(example);
    check("example reachable count", static_cast<std::int64_t>(reachableCount(input, 3)), 22);
    check("part1 example", part1(input), 4268);
    check("part2 example", part2(input), 35332647);
    check("replace leading", pressOn(one("[1->0]"), 10), 0);
    check("multi-digit replace", pressOn(one("[12->3]"), 1212), 33);
    check("part2 refuses > 9999", part2(parse("[2] [*3]")), [] {
        std::int64_t s = 0;  // brute force over the 2-button example: BFS with the plain semantics
        std::vector<bool> seen(10000);
        std::vector<int> st{0};
        seen[0] = true;
        while (!st.empty()) {
            int v = st.back();
            st.pop_back();
            for (int w : {v == 0 ? 2 : v * 10 + 2, v * 3})
                if (w <= 9999 && !seen[w]) seen[w] = true, st.push_back(w);
        }
        for (int v = 0; v < 10000; ++v) if (seen[v]) s += v;
        return s;
    }());
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day05
