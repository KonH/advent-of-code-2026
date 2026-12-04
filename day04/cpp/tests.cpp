// Puzzle examples, runnable from the release binary via --self-test.
#include <array>
#include <cstdint>
#include <print>
#include <string_view>

#include "solution.hpp"

namespace day04 {

namespace {
constexpr std::string_view example = "rgbrgbrgbr\n?rv\no??v???y\n??bg?v??\n??b?????\n???\n";
constexpr std::string_view example2 =
    "rro??\n?g\n?g???\n??r?????\n??g?\n??\nyy?v?o\n???v\nb?g??\n?y??v?or\n????r?o\n??\n?????\n?r??v?r\n";
}

int runSelfTest() {
    int failures = 0;
    auto check = [&](std::string_view name, std::int64_t got, std::int64_t want) {
        if (got != want) {
            std::println("FAIL {}: got {}, want {}", name, got, want);
            ++failures;
        }
    };
    const auto input = parse(example);
    constexpr std::array periods{3, 2, 5, 4, 1, 1};
    for (std::size_t i = 0; i < periods.size(); ++i)
        check(input[i], static_cast<std::int64_t>(minPeriod(input[i])), periods[i]);
    check("part1 example", part1(input), 16);
    check("part2 example", part2(parse(example2)), 16);
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day04
