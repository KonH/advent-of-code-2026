#include "solution.hpp"

#include <algorithm>
#include <numeric>
#include <ranges>

namespace day04 {

Input parse(std::string_view text) {
    Input lines;
    for (auto line : text | std::views::split('\n')) {
        std::string s(line.begin(), line.end());
        while (!s.empty() && (s.back() == '\r' || s.back() == ' ')) s.pop_back();
        if (!s.empty()) lines.push_back(std::move(s));
    }
    return lines;
}

// A program of length `period` reproduces the barcode iff every residue class i mod period
// contains at most one distinct known color.
bool fits(std::string_view code, std::size_t period) {
    for (std::size_t r = 0; r < period; ++r) {
        char seen = '?';
        for (std::size_t i = r; i < code.size(); i += period) {
            const char c = code[i];
            if (c == '?') continue;
            if (seen == '?') seen = c;
            else if (seen != c) return false;
        }
    }
    return true;
}

// Shortest program length; the full barcode (period = length) always fits.
std::size_t minPeriod(std::string_view code) {
    for (std::size_t p = 1; p < code.size(); ++p)
        if (fits(code, p)) return p;
    return std::max<std::size_t>(code.size(), 1);
}

std::int64_t part1(const Input& input) {
    return std::transform_reduce(input.begin(), input.end(), std::int64_t{0}, std::plus{},
                                 [](const std::string& code) { return static_cast<std::int64_t>(minPeriod(code)); });
}

// All lines are one long barcode: same search on the concatenation.
std::int64_t part2(const Input& input) {
    const auto code = input | std::views::join | std::ranges::to<std::string>();
    return static_cast<std::int64_t>(minPeriod(code));
}

}  // namespace day04
