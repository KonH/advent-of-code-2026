// Puzzle examples, runnable from the release binary via --self-test, plus randomised comparisons of the linear
// backward propagation with the general sort-and-merge algorithm.
#include <cstdint>
#include <print>
#include <random>
#include <string>
#include <string_view>
#include <vector>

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

// General reference: same semantics, but the forward direction is evaluated for every candidate in a range.
std::int64_t bruteForce(const Input& in, std::int64_t lo, std::int64_t hi) {
    std::int64_t count = 0;
    for (std::int64_t a = lo; a <= hi; ++a) count += run(in, a) == kItem;
    return count;
}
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
    check("part2 example brute force", bruteForce(parse(kExample), -100000, 100000), 40);
    std::string listed;
    for (auto iv : preimages(parse(kExample), kItem))
        for (auto v = iv.lo; v <= iv.hi; ++v) listed += (listed.empty() ? "" : ", ") + std::to_string(v);
    if (listed != kListed) {
        std::println("FAIL part2 example locations: got {}", listed);
        ++failures;
    }
    // odd whitespace / line breaks are accepted as well
    check("flexible spacing", part2(parse("acc=acc+48 if acc<460\n\n  acc = 1538 - acc \n")), part2(parse(
        "acc = acc + 48 if acc < 460\nacc = 1538 - acc\n")));

    // random small programs: the interval result must contain exactly the values found by brute force
    std::mt19937_64 rng(12345);
    for (int t = 0; t < 300; ++t) {
        std::int64_t scale = std::vector<std::int64_t>{3, 7, 40, 3000}[rng() % 4];
        auto r = [&](std::int64_t s) { return static_cast<std::int64_t>(rng() % (2 * s + 1)) - s; };
        std::string text;
        int n = 1 + static_cast<int>(rng() % 14);
        for (int i = 0; i < n; ++i) {
            if (rng() % 2) text += "acc = acc + " + std::to_string(r(scale));
            else text += "acc = " + std::to_string(r(scale)) + " - acc";
            if (rng() % 3) text += std::string(" if acc ") + (rng() % 2 ? "< " : "> ") + std::to_string(r(scale));
            text += "\n";
        }
        Input in = parse(text);
        if (!in.ok) { std::println("FAIL parse of random program"); ++failures; break; }
        std::int64_t want = bruteForce(in, -200000, 200000);
        auto ivs = preimages(in, kItem);
        std::int64_t got = 0;
        bool inside = true;
        for (auto iv : ivs) {
            got += iv.hi - iv.lo + 1;
            for (auto v = iv.lo; v <= iv.hi && v <= iv.lo + 1000; ++v) inside &= run(in, v) == kItem;
        }
        // values just outside every interval must not map to 2026
        for (auto iv : ivs) inside &= run(in, iv.lo - 1) != kItem && run(in, iv.hi + 1) != kItem;
        if (got != want || !inside) {
            std::println("FAIL random program {}: got {}, brute force {}\n{}", t, got, want, text);
            ++failures;
            break;
        }
    }
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day11
