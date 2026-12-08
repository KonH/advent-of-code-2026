// Puzzle examples, runnable from the release binary via --self-test.
#include <print>
#include <string>
#include <string_view>

#include "solution.hpp"

namespace day08 {

int runSelfTest() {
    int failures = 0;
    auto check = [&](std::string_view name, const std::string& got, std::string_view want) {
        if (got != want) {
            std::println("FAIL {}: got {}, want {}", name, got, want);
            ++failures;
        }
    };
    constexpr std::string_view example = "Seed: abcde\nPassword start: 60\nPassword length: 8\n";
    const auto in = parse(example);
    if (!(in == Input{"abcde", 60, 8})) {
        std::println("FAIL parse");
        ++failures;
    }
    check("step 4 string", extend("abcde", 4), "abcdeacbedccaed");
    check("step 11 string", extend("abcde", 11),
          "abcdeacbedccaedebcaecdebcaaccdebcdeaccdebbedeaccdeacbedeaccdceacbedeacc");
    check("part1 example", part1(in), "dceacbed");
    check("part2 example", part2(in), "edebcaac");
    const auto built = extend("xyzzyq", 200);
    check("letterAt matches brute force", password("xyzzyq", 1, static_cast<std::int64_t>(built.size())), built);
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day08
