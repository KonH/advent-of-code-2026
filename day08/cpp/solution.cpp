#include "solution.hpp"

#include <charconv>
#include <cmath>
#include <ranges>
#include <stdexcept>

namespace day08 {

namespace {

std::string_view trim(std::string_view s) {
    const auto first = s.find_first_not_of(" \t\r");
    if (first == std::string_view::npos) return {};
    return s.substr(first, s.find_last_not_of(" \t\r") - first + 1);
}

std::int64_t toInt(std::string_view s) {
    std::int64_t value = 0;
    if (std::from_chars(s.data(), s.data() + s.size(), value).ec != std::errc{})
        throw std::invalid_argument("not a number: " + std::string(s));
    return value;
}

// Triangular number 1 + 2 + ... + k: how many letters steps 1..k have appended.
constexpr std::int64_t triangle(std::int64_t k) { return k * (k + 1) / 2; }

// Smallest k with triangle(k) >= n (floating-point estimate, corrected exactly).
std::int64_t step(std::int64_t n) {
    auto k = static_cast<std::int64_t>(std::sqrt(2.0 * static_cast<double>(n)));
    while (triangle(k) < n) ++k;
    while (k > 1 && triangle(k - 1) >= n) --k;
    return k;
}

}  // namespace

Input parse(std::string_view text) {
    Input in;
    for (auto part : text | std::views::split('\n')) {
        const std::string_view line(part.begin(), part.end());
        const auto colon = line.find(':');
        if (colon == std::string_view::npos) continue;
        const auto key = trim(line.substr(0, colon));
        const auto value = trim(line.substr(colon + 1));
        if (key == "Seed") in.seed = value;
        else if (key == "Password start") in.start = toInt(value);
        else if (key == "Password length") in.length = toInt(value);
    }
    return in;
}

// A letter appended by step k is a copy of an earlier one (step k writes positions k..2k-1 in reverse), so follow
// the copies back until the position falls inside the seed.
char letterAt(std::string_view seed, std::int64_t position) {
    const auto seedLength = static_cast<std::int64_t>(seed.size());
    auto p = position;
    while (p > seedLength) {
        const auto n = p - seedLength;          // index among all appended letters (1-based)
        const auto k = step(n);                 // the step that appended it
        const auto j = n - triangle(k - 1) - 1; // offset inside step k's block (0-based)
        p = 2 * k - 1 - j;
    }
    return seed[static_cast<std::size_t>(p - 1)];
}

std::string password(std::string_view seed, std::int64_t start, std::int64_t length) {
    return std::views::iota(start, start + length) |
           std::views::transform([seed](std::int64_t p) { return letterAt(seed, p); }) |
           std::ranges::to<std::string>();
}

std::string extend(std::string s, int steps) {
    for (int n = 1; n <= steps; ++n)
        for (int i = 2 * n - 1; i >= n; --i) s.push_back(s[static_cast<std::size_t>(i - 1)]);
    return s;
}

std::string part1(const Input& in) { return password(in.seed, in.start, in.length); }

std::string part2(const Input& in) { return password(in.seed, in.start + part2Offset, in.length); }

}  // namespace day08
