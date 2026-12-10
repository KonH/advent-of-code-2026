#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace day10 {

struct Point {
    int r, c;
};

// One maze: its rows plus the robot ('@') and shelter ('S') positions.
struct Region {
    std::vector<std::string> rows;
    std::vector<Point> robots;
    std::vector<Point> shelters;
};

using Input = std::vector<Region>;

Input parse(std::string_view text);
std::int64_t regionCost(const Region& region);
std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);

// One robot's connected component: moves[tile][dir] -> tile, the robot starts on tile 0, goal[tile] for shelters.
struct Maze {
    std::vector<std::array<int, 4>> moves;
    std::vector<bool> goal;
};

std::vector<Maze> mazes(const Region& region);
std::int64_t broadcastCost(const Region& region);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day10
