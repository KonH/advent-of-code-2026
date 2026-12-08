// Puzzle examples plus brute-force comparisons, runnable via --self-test.
#include <print>
#include <random>
#include <string>

#include "solution.hpp"

namespace day08 {

int runSelfTest() {
    int failures = 0;
    auto check = [&](const std::string& name, const std::string& got, const std::string& want) {
        if (got != want) {
            std::println("FAIL {}: got {}, want {}", name, got, want);
            ++failures;
        }
    };
    const auto in = parse("Seed: abcde\nPassword start: 60\nPassword length: 8\n");
    check("extend 4", extend("abcde", 4), "abcdeacbedccaed");
    check("part1 example", part1(in), "dceacbed");
    check("part2 example", part2(in), "edebcaac");
    std::mt19937 rng(8);
    for (int trial = 0; trial < 300; ++trial) {
        std::string seed;
        const int L = 2 + static_cast<int>(rng() % 15);
        for (int i = 0; i < L; ++i) seed += static_cast<char>('a' + rng() % 26);
        const std::string full = extend(seed, 120);
        const auto len = static_cast<std::int64_t>(rng() % 200);
        const auto start = 1 + static_cast<std::int64_t>(rng() % (full.size() - static_cast<std::size_t>(len)));
        check("range vs brute force", password(seed, start, len), full.substr(static_cast<std::size_t>(start - 1), static_cast<std::size_t>(len)));
    }
    {  // a seed longer than 256 letters takes the plain path
        std::string seed;
        for (int i = 0; i < 300; ++i) seed += static_cast<char>('a' + rng() % 26);
        const std::string full = extend(seed, 60);
        for (int s = 1; s + 40 <= static_cast<int>(full.size()); s += 37)
            check("long seed", password(seed, s, 40), full.substr(static_cast<std::size_t>(s - 1), 40));
    }
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day08
