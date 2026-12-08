#pragma once
#include <array>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace day06 {

inline constexpr std::uint16_t kNone = 0xFFFF;

// Fixed-degree adjacency: a grid light has at most 4 wires, so the neighbours of light `id` are
// adj[4*id .. 4*id+3] (unused slots = kNone, ids are 16-bit). deg[id] = number of distinct wires (0 = unused id).
struct Graph {
    std::vector<std::uint16_t> adj;
    std::vector<std::uint16_t> deg;  // 16-bit: byte stores would alias every other variable of the parser
    int lights = 0;  // number of ids that occur
    int capacity = 0;  // ids 0 .. capacity-1 are addressable
};

using Input = Graph;

struct Anchor {
    int id;
    std::int64_t x, y;
};

struct Point {
    std::int64_t x, y;
    bool operator==(const Point&) const = default;
};

inline constexpr std::array<Anchor, 3> anchors{{{1, 47, 30}, {2, 29, 59}, {3, 56, 35}}};
inline constexpr int targetId = 2026;

Input parse(std::string_view text);
std::int64_t part1(const Input& input);
Point place(const Graph& g, std::span<const Anchor> anchors, int id);
std::string part2(const Input& input);

int runSelfTest();

}  // namespace day06
