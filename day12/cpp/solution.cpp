// Day 12: Unfathomable Workshop. The map is room "T" expanded recursively eight times and then built from mundane
// rooms, each with one door in the middle of every wall. A recursively expanded block also has its doors exactly in
// the middle of its sides, so every room type gets a 4x4 door-to-door distance matrix per level: level 0 by BFS inside
// the mundane diagram, level k by Dijkstra over the n x n grid of sub-blocks (node = sub-block + side) using the
// level k-1 matrices plus one step per doorway. The answer is the root's left -> right distance after 1 + 8 levels.
#include "solution.hpp"

#include <algorithm>
#include <deque>
#include <functional>
#include <queue>
#include <ranges>
#include <tuple>

namespace day12 {

namespace {

struct Step {
    int di, dj;
    Side facing;
};
constexpr std::array<Step, 4> kStep{{{-1, 0, Bottom}, {1, 0, Top}, {0, -1, Right}, {0, 1, Left}}};

std::string_view trim(std::string_view s) {
    while (!s.empty() && (s.front() == ' ' || s.front() == '\r')) s.remove_prefix(1);
    while (!s.empty() && (s.back() == ' ' || s.back() == '\r')) s.remove_suffix(1);
    return s;
}

}  // namespace

Input parse(std::string_view text) {
    Input rooms;
    char name = 0;
    std::vector<std::string> grid;
    auto flush = [&] {
        if (name == 0) return;
        const auto half = static_cast<std::ptrdiff_t>(grid.size() / 2);
        rooms[name] = Room{{grid.begin(), grid.begin() + half}, {grid.begin() + half, grid.end()}};
    };
    for (auto part : text | std::views::split('\n')) {
        const auto line = trim(std::string_view(part.begin(), part.end()));
        if (line.starts_with("Room \"")) {
            flush();
            name = line[6];
            grid.clear();
        } else if (!line.empty()) {
            grid.emplace_back(line);
        }
    }
    flush();
    return rooms;
}

Matrix mundaneDistances(const std::vector<std::string>& walls) {
    const int n = static_cast<int>(walls.size()), m = n / 2;
    const std::array<std::pair<int, int>, 4> doors{{{0, m}, {n - 1, m}, {m, 0}, {m, n - 1}}};
    Matrix result{};
    for (int a = 0; a < 4; ++a) {
        std::vector<std::int64_t> dist(n * n, kInf);
        std::deque<std::pair<int, int>> queue{doors[a]};
        dist[doors[a].first * n + doors[a].second] = 0;
        while (!queue.empty()) {
            const auto [y, x] = queue.front();
            queue.pop_front();
            for (auto [ny, nx] : {std::pair{y + 1, x}, {y - 1, x}, {y, x + 1}, {y, x - 1}}) {
                if (ny < 0 || ny >= n || nx < 0 || nx >= n || walls[ny][nx] != '.' || dist[ny * n + nx] != kInf)
                    continue;
                dist[ny * n + nx] = dist[y * n + x] + 1;
                queue.emplace_back(ny, nx);
            }
        }
        for (int b = 0; b < 4; ++b) result[a][b] = dist[doors[b].first * n + doors[b].second];
    }
    return result;
}

Matrix expand(const std::vector<std::string>& names, const std::map<char, Matrix>& dist) {
    const int n = static_cast<int>(names.size()), m = n / 2;
    auto id = [n](int i, int j, int side) { return (i * n + j) * 4 + side; };
    const std::array<int, 4> entry{id(0, m, Top), id(n - 1, m, Bottom), id(m, 0, Left), id(m, n - 1, Right)};
    Matrix result{};
    std::vector<std::int64_t> best(n * n * 4);
    using Item = std::pair<std::int64_t, int>;
    for (int a = 0; a < 4; ++a) {
        std::ranges::fill(best, kInf);
        std::priority_queue<Item, std::vector<Item>, std::greater<>> queue;
        auto relax = [&](int node, std::int64_t d) {
            if (d >= best[node]) return;
            best[node] = d;
            queue.emplace(d, node);
        };
        relax(entry[a], 0);
        while (!queue.empty()) {
            const auto [d, node] = queue.top();
            queue.pop();
            if (d > best[node]) continue;
            const int cell = node / 4, side = node % 4, i = cell / n, j = cell % n;
            const auto& inner = dist.at(names[i][j])[side];
            for (int other = 0; other < 4; ++other)
                if (other != side && inner[other] < kInf) relax(cell * 4 + other, d + inner[other]);
            const auto [di, dj, facing] = kStep[side];
            if (i + di >= 0 && i + di < n && j + dj >= 0 && j + dj < n) relax(id(i + di, j + dj, facing), d + 1);
        }
        for (int b = 0; b < 4; ++b) result[a][b] = best[entry[b]];
    }
    return result;
}

std::int64_t solve(const Input& input, int expansions) {
    std::map<char, Matrix> dist;
    for (const auto& [name, room] : input) dist[name] = mundaneDistances(room.walls);
    for (int level = 0; level <= expansions; ++level) {  // +1: the root itself is deployed in recursive mode
        std::map<char, Matrix> next;
        for (const auto& [name, room] : input) next[name] = expand(room.names, dist);
        dist = std::move(next);
    }
    const auto answer = dist.at(kRoot)[Left][Right];
    return answer < kInf ? answer : -1;
}

std::int64_t part1(const Input& input) { return solve(input, kExpansions); }

// Day 12 has no second puzzle: the last star is awarded for collecting all the others.
std::int64_t part2(const Input&) { return 0; }

}  // namespace day12
