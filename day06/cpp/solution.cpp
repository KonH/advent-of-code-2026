#include "solution.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <stdexcept>
#include <queue>
#include <ranges>
#include <utility>

namespace day06 {

namespace {

int toInt(std::string_view s) {
    int v = 0;
    std::from_chars(s.data(), s.data() + s.size(), v);
    return v;
}

std::string_view view(auto&& range) { return {range.begin(), range.end()}; }

}  // namespace

// Lines "7-8" / "5-7,6,2": a light id, a dash, and the ids it is wired to (both directions).
Input parse(std::string_view text) {
    std::vector<std::pair<int, int>> edges;
    int maxId = 0;
    for (auto lineRange : text | std::views::split('\n')) {
        auto line = view(lineRange);
        auto dash = line.find('-');
        if (dash == std::string_view::npos) continue;
        int a = toInt(line.substr(0, dash));
        maxId = std::max(maxId, a);
        for (auto part : line.substr(dash + 1) | std::views::split(',')) {
            int b = toInt(view(part));
            maxId = std::max(maxId, b);
            edges.emplace_back(a, b);
        }
    }
    Graph g{std::vector<std::vector<int>>(maxId + 1), {}};
    auto link = [&](int from, int to) {
        auto& list = g.adjacent[from];
        if (list.empty()) g.ids.push_back(from);
        if (std::ranges::find(list, to) == list.end()) list.push_back(to);
    };
    for (auto [a, b] : edges) {
        link(a, b);
        link(b, a);
    }
    return g;
}

// Breadth-first search: the number of wires between `start` and every light (-1 = unreachable / unused).
std::vector<int> distances(const Graph& g, int start) {
    std::vector<int> dist(g.adjacent.size(), -1);
    dist[start] = 0;
    std::queue<int> queue;
    queue.push(start);
    while (!queue.empty()) {
        int v = queue.front();
        queue.pop();
        for (int w : g.adjacent[v])
            if (dist[w] < 0) {
                dist[w] = dist[v] + 1;
                queue.push(w);
            }
    }
    return dist;
}

// Corners are the only lights with two wires. Graph distance from a corner is the Manhattan distance, so with
// corner A at (0, 0) and an adjacent corner B at (0, n-1): dA = r + c, dB = r + (n-1-c) -> r and c of every light.
Grid untangle(const Graph& g) {
    const int n = static_cast<int>(std::lround(std::sqrt(static_cast<double>(g.ids.size()))));
    auto isCorner = [&](int id) { return g.adjacent[id].size() == 2; };
    const int cornerA = *std::ranges::find_if(g.ids, isCorner);
    const auto fromA = distances(g, cornerA);
    const int cornerB =
        *std::ranges::find_if(g.ids, [&](int id) { return isCorner(id) && fromA[id] == n - 1; });
    const auto fromB = distances(g, cornerB);
    Grid grid{n, std::vector<int>(static_cast<std::size_t>(n) * n)};
    for (int id : g.ids) {
        int row = (fromA[id] + fromB[id] - (n - 1)) / 2;
        int col = (fromA[id] - fromB[id] + (n - 1)) / 2;
        grid.cells[row * n + col] = id;
    }
    return grid;
}

std::int64_t part1(const Input& input) {
    const auto grid = untangle(input);
    return grid[grid.size / 2, grid.size / 2];
}

namespace {

// One of the eight rotations/reflections of the square: maps a grid offset (dRow, dCol) to (dx, dy).
struct Orientation {
    bool swap;
    int signX, signY;

    constexpr Point apply(std::int64_t dRow, std::int64_t dCol) const {
        return swap ? Point{signX * dCol, signY * dRow} : Point{signX * dRow, signY * dCol};
    }
};

constexpr auto orientations = [] {
    std::array<Orientation, 8> all{};
    std::size_t i = 0;
    for (bool swap : {false, true})
        for (int sx : {1, -1})
            for (int sy : {1, -1}) all[i++] = {swap, sx, sy};
    return all;
}();

}  // namespace

// Try the eight orientations; for each, the spacing between neighbouring lights is fixed by the first anchor pair
// and must reproduce every anchor exactly. Returns where light `id` ends up.
Point place(const Graph& g, std::span<const Anchor> anchorList, int id) {
    const auto grid = untangle(g);
    struct Cell {
        std::int64_t row, col;
    };
    std::vector<Cell> where(g.adjacent.size());
    for (std::size_t i = 0; i < grid.cells.size(); ++i)
        where[grid.cells[i]] = {static_cast<std::int64_t>(i / grid.size), static_cast<std::int64_t>(i % grid.size)};
    const Anchor& origin = anchorList[0];
    const Cell o0 = where[origin.id];
    auto offset = [&](const Orientation& o, int light) {
        return o.apply(where[light].row - o0.row, where[light].col - o0.col);
    };

    for (const auto& o : orientations) {
        const Point u = offset(o, anchorList[1].id);
        const Point d{anchorList[1].x - origin.x, anchorList[1].y - origin.y};
        const std::int64_t spacing = u.x != 0 ? d.x / u.x : d.y / u.y;  // plane units per wire
        if (spacing <= 0) continue;
        const bool fits = std::ranges::all_of(anchorList, [&](const Anchor& a) {
            const Point p = offset(o, a.id);
            return origin.x + spacing * p.x == a.x && origin.y + spacing * p.y == a.y;
        });
        if (!fits) continue;
        const Point t = offset(o, id);
        return {origin.x + spacing * t.x, origin.y + spacing * t.y};
    }
    throw std::runtime_error("no orientation matches the anchors");
}

std::string part2(const Input& input) {
    const Point p = place(input, anchors, targetId);
    return std::format("{},{}", p.x, p.y);
}

}  // namespace day06
