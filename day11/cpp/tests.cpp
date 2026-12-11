// Puzzle examples, runnable from the release binary via --self-test.
#include <cstdint>
#include <print>
#include <string>
#include <string_view>

#include "solution.hpp"

namespace day11 {

namespace {
constexpr std::string_view kExample = R"(acc = acc + 48 if acc < 460
acc = 1538 - acc
acc = 2109 - acc if acc > 1055
acc = acc + 513
acc = acc + -8 if acc > 1554
acc = 3937 - acc
acc = 4773 - acc if acc > 2385
acc = acc + 1 if acc > 2380
acc = 4765 - acc if acc < 2382
acc = acc + -1 if acc < 2384
acc = 4769 - acc if acc < 2385
acc = acc + -359
)";
constexpr std::string_view kListed =
    "412, 415, 416, 421, 422, 423, 424, 429, 430, 433, 438, 441, 442, 447, "
    "448, 449, 450, 455, 456, 459, 460, 463, 464, 469, 470, 471, 472, 477, "
    "478, 481, 486, 489, 490, 495, 496, 497, 498, 503, 504, 507";
}  // namespace

int runSelfTest() {
    int failures = 0;
    auto check = [&](std::string_view name, std::int64_t got, std::int64_t want) {
        if (got != want) {
            std::println("FAIL {}: got {}, want {}", name, got, want);
            ++failures;
        }
    };
    check("acc + -3 from 11", run(parse("acc = acc + -3"), 11), 8);
    check("93 - acc from 8", run(parse("acc = 93 - acc"), 8), 85);
    check("condition true", run(parse("acc = acc + 10 if acc < 100"), 90), 100);
    check("condition false", run(parse("acc = acc + 10 if acc < 100"), 100), 100);
    check("part1 example", part1(parse(kExample)), 3545);
    check("part2 example", part2(parse(kExample)), 40);
    std::string listed;
    for (auto iv : preimages(parse(kExample), kItem))
        for (auto v = iv.lo; v <= iv.hi; ++v) listed += (listed.empty() ? "" : ", ") + std::to_string(v);
    if (listed != kListed) {
        std::println("FAIL part2 example locations: got {}", listed);
        ++failures;
    }
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day11
