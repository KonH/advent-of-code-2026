#include "solution.hpp"

#include <ranges>

namespace day__DD__ {

Input parse(std::string_view text) {
    Input lines;
    for (auto line : text | std::views::split('\n'))
        if (!line.empty()) lines.emplace_back(line.begin(), line.end());
    return lines;
}

std::int64_t part1(const Input&) { return 0; }

std::int64_t part2(const Input&) { return 0; }

}  // namespace day__DD__
