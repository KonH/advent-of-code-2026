// Day 10: Icy Expanse. Every region is a grid maze with robots and shelters.
// Part 1: the cheapest way to bring one robot to one shelter is its shortest path (BFS); a region then needs the
// cheapest one-to-one assignment of robots to shelters, a dynamic programme over subsets of used shelters.
// Part 2 (broadcast): every robot is alone in its walled-off maze, so a region is a product of small deterministic
// automata. A* searches the joint state with the admissible heuristic "max over all robot pairs of the exact
// remaining distance of that pair alone", precomputed by reverse BFS over each pair's product state space.
#include "solution.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <deque>
#include <functional>
#include <limits>
#include <map>
#include <queue>
#include <set>
#include <stdexcept>
#include <unordered_map>
#include <numeric>
#include <ranges>

namespace day10 {

namespace {

constexpr int kInf = std::numeric_limits<int>::max();

Region parseRegion(std::string_view block) {
    Region region;
    for (auto part : block | std::views::split('\n')) {
        std::string_view line(part.begin(), part.end());
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);
        if (line.empty()) continue;
        const int r = static_cast<int>(region.rows.size());
        for (auto [c, ch] : line | std::views::enumerate) {
            if (ch == '@') region.robots.push_back({r, static_cast<int>(c)});
            if (ch == 'S') region.shelters.push_back({r, static_cast<int>(c)});
        }
        region.rows.emplace_back(line);
    }
    return region;
}

// Moves from start to every tile (kInf if unreachable), indexed [row][col].
std::vector<std::vector<int>> bfs(const std::vector<std::string>& rows, Point start) {
    std::vector<std::vector<int>> dist;
    for (const auto& row : rows) dist.emplace_back(row.size(), kInf);
    dist[start.r][start.c] = 0;
    std::deque<Point> queue{start};
    const auto open = [&](int r, int c) {
        return r >= 0 && r < std::ssize(rows) && c >= 0 && c < std::ssize(rows[r]) && rows[r][c] != '#';
    };
    while (!queue.empty()) {
        const auto [r, c] = queue.front();
        queue.pop_front();
        for (const auto [nr, nc] : std::array<Point, 4>{{{r - 1, c}, {r + 1, c}, {r, c - 1}, {r, c + 1}}}) {
            if (open(nr, nc) && dist[nr][nc] == kInf) {
                dist[nr][nc] = dist[r][c] + 1;
                queue.push_back({nr, nc});
            }
        }
    }
    return dist;
}

// Minimum total cost of giving every robot (row) its own shelter (column).
std::int64_t minAssignment(const std::vector<std::vector<int>>& cost, std::size_t shelters) {
    const auto robots = static_cast<int>(cost.size());
    constexpr auto none = std::numeric_limits<std::int64_t>::max();
    std::vector<std::int64_t> best(std::size_t{1} << shelters, none);
    best[0] = 0;
    std::int64_t result = none;
    for (std::size_t mask = 0; mask < best.size(); ++mask) {
        if (best[mask] == none) continue;
        const int i = std::popcount(mask);
        if (i == robots) {
            result = std::min(result, best[mask]);
            continue;
        }
        for (std::size_t j = 0; j < shelters; ++j) {
            if ((mask >> j & 1) == 0 && cost[i][j] != kInf) {
                auto& next = best[mask | std::size_t{1} << j];
                next = std::min(next, best[mask] + cost[i][j]);
            }
        }
    }
    return result;
}

}  // namespace

Input parse(std::string_view text) {
    Input regions;
    std::size_t pos = 0;
    while (pos < text.size()) {
        auto end = text.find("\n\n", pos);
        if (end == std::string_view::npos) end = text.size();
        auto region = parseRegion(text.substr(pos, end - pos));
        if (!region.rows.empty()) regions.push_back(std::move(region));
        pos = end + 2;
    }
    return regions;
}

std::int64_t regionCost(const Region& region) {
    std::vector<std::vector<int>> cost;
    for (const auto& robot : region.robots) {
        const auto dist = bfs(region.rows, robot);
        cost.push_back(region.shelters | std::views::transform([&](Point s) { return dist[s.r][s.c]; }) |
                       std::ranges::to<std::vector>());
    }
    return minAssignment(cost, region.shelters.size());
}

std::int64_t part1(const Input& input) {
    return std::ranges::fold_left(input | std::views::transform(regionCost), std::int64_t{1}, std::multiplies{});
}

namespace {

constexpr std::array<Point, 4> kDirs{{{-1, 0}, {1, 0}, {0, -1}, {0, 1}}};

// Exact broadcast distance to a joint goal for robots a and b alone, per state x * b.size + y.
std::vector<int> pairDistances(const Maze& a, const Maze& b) {
    using Preds = std::array<std::vector<std::vector<int>>, 4>;
    const auto preds = [](const Maze& m) {
        Preds p;
        for (auto& v : p) v.resize(m.moves.size());
        for (auto [t, row] : m.moves | std::views::enumerate)
            for (int d = 0; d < 4; ++d) p[d][row[d]].push_back(static_cast<int>(t));
        return p;
    };
    const Preds pa = preds(a), pb = preds(b);
    const auto nb = static_cast<int>(b.moves.size());
    std::vector<int> dist(a.moves.size() * b.moves.size(), kInf);
    std::deque<std::pair<int, int>> queue;
    for (int x = 0; x < std::ssize(a.moves); ++x)
        for (int y = 0; y < nb; ++y)
            if (a.goal[x] && b.goal[y]) {
                dist[x * nb + y] = 0;
                queue.emplace_back(x, y);
            }
    while (!queue.empty()) {
        const auto [x, y] = queue.front();
        queue.pop_front();
        const int nd = dist[x * nb + y] + 1;
        for (int d = 0; d < 4; ++d)
            for (int px : pa[d][x])
                for (int py : pb[d][y])
                    if (dist[px * nb + py] == kInf) {
                        dist[px * nb + py] = nd;
                        queue.emplace_back(px, py);
                    }
    }
    return dist;
}

struct PairTable {
    std::size_t i, j;
    int nb;
    std::vector<int> dist;
};

using State = std::vector<std::uint16_t>;

struct StateHash {
    std::size_t operator()(const State& s) const noexcept {
        std::size_t h = 0;
        for (auto v : s) h = h * 1000003u ^ v;
        return h;
    }
};

}  // namespace

std::vector<Maze> mazes(const Region& region) {
    const auto shelters = region.shelters | std::views::transform([](Point p) { return std::pair{p.r, p.c}; }) |
                          std::ranges::to<std::set>();
    const auto& rows = region.rows;
    const auto open = [&](int r, int c) {
        return r >= 0 && r < std::ssize(rows) && c >= 0 && c < std::ssize(rows[r]) && rows[r][c] != '#';
    };
    std::set<std::pair<int, int>> owned;
    std::vector<Maze> result;
    for (const auto robot : region.robots) {
        if (!owned.insert({robot.r, robot.c}).second) throw std::runtime_error("two robots share one maze");
        std::vector<Point> tiles{robot};
        std::map<std::pair<int, int>, int> index{{{robot.r, robot.c}, 0}};
        for (std::size_t q = 0; q < tiles.size(); ++q)
            for (const auto [dr, dc] : kDirs) {
                const Point n{tiles[q].r + dr, tiles[q].c + dc};
                if (open(n.r, n.c) && index.try_emplace({n.r, n.c}, static_cast<int>(tiles.size())).second) {
                    owned.insert({n.r, n.c});
                    tiles.push_back(n);
                }
            }
        Maze m;
        for (auto [i, t] : tiles | std::views::enumerate) {
            std::array<int, 4> row{};
            for (int d = 0; d < 4; ++d) {
                const auto it = index.find({t.r + kDirs[d].r, t.c + kDirs[d].c});
                row[d] = it == index.end() ? static_cast<int>(i) : it->second;
            }
            m.moves.push_back(row);
            m.goal.push_back(shelters.contains({t.r, t.c}));
        }
        result.push_back(std::move(m));
    }
    return result;
}

std::int64_t broadcastCost(const Region& region) {
    const auto ms = mazes(region);
    if (ms.empty()) return 0;
    std::vector<PairTable> pairs;
    for (std::size_t i = 0; i < ms.size(); ++i)
        for (std::size_t j = i + 1; j < ms.size(); ++j)
            pairs.push_back({i, j, static_cast<int>(ms[j].moves.size()), pairDistances(ms[i], ms[j])});
    if (pairs.empty())  // a single robot: pair it with itself
        pairs.push_back({0, 0, static_cast<int>(ms[0].moves.size()), pairDistances(ms[0], ms[0])});
    const auto h = [&](const State& s) {
        return std::ranges::max(pairs | std::views::transform([&](const PairTable& p) {
                                    return p.dist[s[p.i] * p.nb + s[p.j]];
                                }));
    };
    using Node = std::tuple<int, int, State>;  // f, g, state
    std::priority_queue<Node, std::vector<Node>, std::greater<>> open;
    std::unordered_map<State, int, StateHash> best;
    State start(ms.size(), 0);
    best[start] = 0;
    open.emplace(h(start), 0, start);
    while (!open.empty()) {
        auto [f, g, state] = open.top();
        open.pop();
        if (g > best[state]) continue;
        bool done = true;
        for (std::size_t i = 0; i < ms.size(); ++i) done = done && ms[i].goal[state[i]];
        if (done) return g;
        for (int d = 0; d < 4; ++d) {
            State next(ms.size());
            for (std::size_t i = 0; i < ms.size(); ++i) next[i] = static_cast<std::uint16_t>(ms[i].moves[state[i]][d]);
            if (const auto it = best.find(next); it != best.end() && it->second <= g + 1) continue;
            if (const int hv = h(next); hv != kInf) {
                best[next] = g + 1;
                open.emplace(g + 1 + hv, g + 1, std::move(next));
            }
        }
    }
    throw std::runtime_error("the robots can never all be in shelters at once");
}

std::int64_t part2(const Input& input) {
    return std::ranges::fold_left(input | std::views::transform(broadcastCost), std::int64_t{1}, std::multiplies{});
}

}  // namespace day10
