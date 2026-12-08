// Advent of Code 2026, day __D__ (optimized set).
//   day__DD__ <input>             print both answers
//   day__DD__ <input> --bench N   also print median in-process timings over N iterations
//   day__DD__ --self-test         run the puzzle examples
// Same harness and timing protocol as the baseline: the file is read once, then parse / part 1 / part 2 are timed
// separately with steady_clock and the medians are printed.
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <print>
#include <sstream>
#include <string>
#include <string_view>
#include <type_traits>
#include <vector>

#include "solution.hpp"

namespace {

using Clock = std::chrono::steady_clock;

std::int64_t median(std::vector<Clock::duration>& d) {
    std::ranges::nth_element(d, d.begin() + d.size() / 2);
    return std::chrono::duration_cast<std::chrono::nanoseconds>(d[d.size() / 2]).count();
}

template <class T>
std::int64_t fold(const T& v) {  // anti-optimisation sink for numeric and text answers
    if constexpr (std::is_arithmetic_v<T>) return static_cast<std::int64_t>(v);
    else return static_cast<std::int64_t>(v.size());
}

void bench(const std::string& text, int n) {
    std::vector<Clock::duration> parse(n), p1(n), p2(n);
    std::int64_t sink = 0;
    for (int i = 0; i < n; ++i) {
        auto t0 = Clock::now();
        auto input = day__DD__::parse(text);
        auto t1 = Clock::now();
        sink ^= fold(day__DD__::part1(input));
        auto t2 = Clock::now();
        sink ^= fold(day__DD__::part2(input));
        auto t3 = Clock::now();
        parse[i] = t1 - t0, p1[i] = t2 - t1, p2[i] = t3 - t2;
    }
    std::println("bench iters={} parse_ns={} part1_ns={} part2_ns={} sink={}", n, median(parse), median(p1),
                 median(p2), sink & 1);
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string_view> args(argv + 1, argv + argc);
    if (args.size() == 1 && args[0] == "--self-test") return day__DD__::runSelfTest();
    if (args.empty()) {
        std::println(stderr, "usage: day__DD__ <input> [--bench N] | --self-test");
        return 2;
    }
    std::ifstream file{std::string(args[0]), std::ios::binary};
    if (!file) {
        std::println(stderr, "cannot open {}", args[0]);
        return 1;
    }
    std::ostringstream buf;
    buf << file.rdbuf();
    const std::string text = std::move(buf).str();

    const auto input = day__DD__::parse(text);
    std::println("part1: {}", day__DD__::part1(input));
    std::println("part2: {}", day__DD__::part2(input));
    if (args.size() == 3 && args[1] == "--bench") bench(text, std::stoi(std::string(args[2])));
    return 0;
}
