#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace day06 {

// The wiring manual as an undirected graph: adjacent[id] lists the neighbours of light `id` (empty for unused
// ids), `ids` holds every light id that occurs, in first-seen order.
struct Graph {
    std::vector<std::vector<int>> adjacent;
    std::vector<int> ids;
};

// The untangled square: cells[row * size + col] is the light id at that position.
struct Grid {
    int size = 0;
    std::vector<int> cells;

    int operator[](int row, int col) const { return cells[row * size + col]; }
};

using Input = Graph;

// A light that must end up at the given coordinates.
struct Anchor {
    int id;
    std::int64_t x, y;
};

struct Point {
    std::int64_t x, y;
    bool operator==(const Point&) const = default;
};

// Part 2: lights 1, 2 and 3 must land on these coordinates (from the puzzle statement).
inline constexpr std::array<Anchor, 3> anchors{{{1, 47, 30}, {2, 29, 59}, {3, 56, 35}}};
inline constexpr int targetId = 2026;

Input parse(std::string_view text);
std::vector<int> distances(const Graph& g, int start);
Grid untangle(const Graph& g);
std::int64_t part1(const Input& input);
Point place(const Graph& g, std::span<const Anchor> anchors, int id);
std::string part2(const Input& input);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day06
