#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace day12 {

// All room types in flat arrays: room r's recursive grid is names[r*n*n ...] (room indices, row-major), its mundane
// diagram open[r*n*n ...] (1 = floor). root = index of room 'T' (-1 if missing).
struct Input {
    int rooms = 0, n = 0, root = -1;
    std::vector<std::uint8_t> names;
    std::vector<std::uint8_t> open;
};

inline constexpr std::int64_t kInf = INT64_MAX / 4;
inline constexpr int kExpansions = 8;

Input parse(std::string_view text);
std::int64_t solve(const Input& input, int expansions);           // -1 if there is no path
std::int64_t solveReference(const Input& input, int expansions);  // plain Dijkstra over all (sub-block, side) nodes
std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day12
