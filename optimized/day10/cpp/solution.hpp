#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace day10 {

// One region as a flat grid with a one-tile '#' border (stride = width + 2), plus robot / shelter tile indices.
struct Region {
    int height = 0, width = 0, stride = 0;
    std::vector<std::uint8_t> open;  // 1 = path / shelter / robot, 0 = crystal or border
    std::vector<std::uint8_t> shelter;
    std::vector<std::int32_t> robots;
};

using Input = std::vector<Region>;

Input parse(std::string_view text);
std::int64_t regionCost(const Region& region);         // part 1, one region (fast path + validated fallback)
std::int64_t regionCostGeneric(const Region& region);  // part 1 general path: subset DP over all shelters
// part 2, one region; useExact = false skips the exact pair tables (tests the path-SCS bound on small mazes)
std::int64_t broadcastCost(const Region& region, bool useExact = true);
std::int64_t broadcastCostGeneric(const Region& region);  // part 2 general path (vector states, simple bound)
std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day10
