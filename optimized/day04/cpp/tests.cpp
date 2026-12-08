// Puzzle examples, runnable from the release binary via --self-test.
#include <array>
#include <cstdint>
#include <print>
#include <string>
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
    for (std::size_t i = 0; i < periods.size(); ++i) {
        const auto start = input.lineStart[i];
        const int n = static_cast<int>(input.lineStart[i + 1] - start);
        check("line " + std::to_string(i), minPeriod(input.codes.data() + start, n), periods[i]);
    }
    // a conflict hidden behind '?' ("r?b" with period 1 pairs only r-? and ?-b), and long-period inputs
    check("hidden conflict", part1(parse("r?b\n")), 3);
    // random periodic barcodes (lengths up to 400, periods up to 150) against a brute-force reference
    std::uint64_t seed = 12345;
    auto rnd = [&](int m) { seed = seed * 6364136223846793005ull + 1442695040888963407ull; return static_cast<int>((seed >> 33) % m); };
    std::string many;
    std::int64_t manyWant = 0;
    for (int t = 0; t < 600; ++t) {
        const bool shortLine = t >= 300;  // the second half: part 1 style lines of 1..12 symbols
        const int n = shortLine ? 1 + rnd(12) : 1 + rnd(400), period = 1 + rnd(shortLine ? 6 : 150);
        std::string base, text;
        for (int i = 0; i < period; ++i) base += "roygbv"[rnd(6)];
        for (int i = 0; i < n; ++i) text += rnd(100) < (shortLine ? 50 : 80) ? '?' : (rnd(100) < 2 ? "roygbv"[rnd(6)] : base[i % period]);
        int want = std::max(n, 1);
        for (int p = 1; p < n; ++p) {
            bool ok = true;
            for (int i = 0; i < n && ok; ++i)
                for (int j = i + p; j < n && ok; j += p)
                    ok = text[i] == '?' || text[j] == '?' || text[i] == text[j];
            if (ok) { want = p; break; }
        }
        if (shortLine) {
            many += text + "\n";
            manyWant += want;
        } else {
            check("random " + text, part2(parse(text + "\n")), want);
        }
    }
    check("random short lines (part 1)", part1(parse(many)), manyWant);
    check("part1 example", part1(input), 16);
    check("part2 example", part2(parse(example2)), 16);
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day04
