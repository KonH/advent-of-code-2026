// Day 9: Peaceful Parlor. Every trace connects in exactly two of the four directions and connections are mutual, so
// each side of each trace tile has an edge state: connected, not connected or unknown. Local rules (mirroring across
// shared edges, and the degree rule "exactly two connections") are propagated with a work queue until stable; tiles
// whose four sides are decided then have a known shape.
#include "solution.hpp"

#include <algorithm>
#include <numeric>
#include <bit>
#include <deque>
#include <ranges>

namespace day09 {

namespace {
constexpr std::uint8_t all = 0b1111;

std::uint8_t portMask(char ch) {
    switch (ch) {
        case '|': return 0b0101;
        case '-': return 0b1010;
        case 'F': return 0b0110;
        case '7': return 0b1100;
        case 'L': return 0b0011;
        case 'J': return 0b1001;
        default: return 0;
    }
}

/// Base print time of the shape with this port mask (0 if the mask is not a shape).
std::int64_t cost(std::uint8_t mask) {
    switch (mask) {
        case 0b0101: return 2;   // |
        case 0b1010: return 3;   // -
        case 0b0110: return 5;   // F
        case 0b1100: return 7;   // 7
        case 0b0011: return 11;  // L
        case 0b1001: return 13;  // J
        default: return 0;
    }
}
}  // namespace

Board parse(std::string_view text) {
    std::vector<std::string> rows;
    for (auto line : text | std::views::split('\n')) {
        std::string s(line.begin(), line.end());
        while (!s.empty() && (s.back() == '\r' || s.back() == ' ')) s.pop_back();
        if (!s.empty()) rows.push_back(std::move(s));
    }
    Board b;
    b.height = static_cast<int>(rows.size());
    b.width = static_cast<int>(rows[0].size());
    b.stride = b.width + 2;
    const auto n = static_cast<std::size_t>(b.stride) * (b.height + 2);
    b.obst.assign(n, 1);
    b.known.assign(n, 0);
    for (int r = 0; r < b.height; ++r)
        for (int c = 0; c < b.width; ++c) {
            const char ch = rows[r][c];
            if (ch == '#') continue;
            const int i = (r + 1) * b.stride + c + 1;
            b.obst[i] = 0;
            b.known[i] = portMask(ch);
        }
    return b;
}

std::pair<std::vector<std::uint8_t>, std::vector<std::uint8_t>> deduce(const Board& b) {
    const int stride = b.stride;
    const std::size_t n = b.obst.size();
    const auto& obst = b.obst;
    std::vector<std::uint8_t> yes(n, 0), no(n, 0);
    const int dirs[4] = {-stride, 1, stride, -1};
    const std::uint8_t opp[4] = {4, 8, 1, 2};
    std::deque<int> queue;
    std::vector<std::uint8_t> queued(n, 0);
    for (std::size_t i = 0; i < n; ++i) {
        if (obst[i]) continue;
        const std::uint8_t k = b.known[i];
        std::uint8_t blocked = 0;
        for (int d = 0; d < 4; ++d)
            if (obst[i + dirs[d]]) blocked |= static_cast<std::uint8_t>(1 << d);
        yes[i] = k;
        no[i] = static_cast<std::uint8_t>(blocked | (k ? (all ^ k) : 0));
        queue.push_back(static_cast<int>(i));
        queued[i] = 1;
    }
    while (!queue.empty()) {
        const int i = queue.front();
        queue.pop_front();
        queued[i] = 0;
        int y = yes[i], m = no[i];
        for (int d = 0; d < 4; ++d) {
            const int j = i + dirs[d];
            if (obst[j]) continue;
            const int bit = 1 << d, obit = opp[d];
            bool changed = false;
            if ((y & bit) && !(yes[j] & obit)) { yes[j] |= static_cast<std::uint8_t>(obit); changed = true; }
            if ((m & bit) && !(no[j] & obit)) { no[j] |= static_cast<std::uint8_t>(obit); changed = true; }
            if (changed && !queued[j]) { queued[j] = 1; queue.push_back(j); }
        }
        const int poss = all & ~m;
        if (y != poss && std::popcount(static_cast<unsigned>(poss)) == 2) y = poss;
        if (m != (all ^ y) && std::popcount(static_cast<unsigned>(y)) == 2) m = all ^ y;
        if (y != yes[i] || m != no[i]) {
            yes[i] = static_cast<std::uint8_t>(y);
            no[i] = static_cast<std::uint8_t>(m);
            if (!queued[i]) { queued[i] = 1; queue.push_back(i); }
        }
    }
    return {std::move(yes), std::move(no)};
}

std::int64_t part1(const Input& b) {
    const auto [yes, no] = deduce(b);
    std::int64_t total = 0;
    for (int r = 0; r < b.height; ++r) {
        const int rowBase = (r + 1) * b.stride + 1;
        for (int c = 0; c < b.width; ++c) {
            const int i = rowBase + c;
            if (b.obst[i]) continue;
            if ((yes[i] | no[i]) == all) total += cost(yes[i]) * (1 + r + 1000LL * c);
        }
    }
    return total;
}



// ---------- Part 2: one single closed loop ----------
// Depth-first search over the edges left undecided by the local rules (fixed order, "connected" tried first).
// A union-find with undo rejects every connected edge that closes a cycle unless the cycle contains every trace tile.
namespace {

constexpr std::uint8_t kAll = 0b1111;
constexpr int kOpp[4] = {2, 3, 0, 1};

int pop4(int x) { return std::popcount(static_cast<unsigned>(x & 0b1111)); }

class LoopSearch {
public:
    explicit LoopSearch(const Board& b) : b_(b), dirs_{-b.stride, 1, b_.stride, -1} {
        const std::size_t n = b_.obst.size();
        yes_.assign(n, 0);
        no_.assign(n, 0);
        queued_.assign(n, 0);
        parent_.resize(n);
        size_.assign(n, 1);
        std::iota(parent_.begin(), parent_.end(), 0);
        for (int r = 0; r < b_.height; ++r) {
            const int rowBase = (r + 1) * b_.stride + 1;
            for (int c = 0; c < b_.width; ++c)
                if (!b_.obst[rowBase + c]) cells_.push_back({r, c, rowBase + c});
        }
    }

    std::int64_t solve() {
        if (!initial()) return 0;
        std::vector<std::pair<int, int>> edges;
        for (const auto& cell : cells_)
            for (int d = 1; d <= 2; ++d)
                if (((yes_[cell.index] | no_[cell.index]) & (1 << d)) == 0) edges.emplace_back(cell.index, d);
        std::int64_t total = 0;
        search(edges, 0, total);
        return total;
    }

private:
    struct Cell { int row, col, index; };
    struct Change { int cell; std::uint8_t yes, no; };
    struct Merge { int child, parentSize; };  // child < 0: a redundant union (cycle through all traces)

    const Board& b_;
    int dirs_[4];
    std::vector<std::uint8_t> yes_, no_, queued_;
    std::vector<int> queue_, parent_, size_;
    std::size_t head_ = 0;
    std::vector<Change> trail_;
    std::vector<Merge> ufTrail_;
    std::vector<Cell> cells_;

    void push(int i) {
        if (!b_.obst[i] && !queued_[i]) { queued_[i] = 1; queue_.push_back(i); }
    }

    int find(int a) const {
        while (parent_[a] != a) a = parent_[a];
        return a;
    }

    bool unionCells(int a, int b) {
        a = find(a);
        b = find(b);
        if (a == b) {
            if (size_[a] != static_cast<int>(cells_.size())) return false;  // loop that misses some traces
            ufTrail_.push_back({-1, -1});
            return true;
        }
        if (size_[a] < size_[b]) std::swap(a, b);
        ufTrail_.push_back({b, size_[a]});
        parent_[b] = a;
        size_[a] += size_[b];
        return true;
    }

    /// Sets side d of cell i and the opposite side of its neighbour to 1 = connected / 2 = not connected.
    bool setSide(int i, int d, int value) {
        const int j = i + dirs_[d];
        const int od = kOpp[d];
        const bool newly = ((yes_[i] | no_[i]) & (1 << d)) == 0;
        const int cs[2] = {i, j};
        const int bs[2] = {d, od};
        for (int t = 0; t < 2; ++t) {
            const int cell = cs[t], bit = 1 << bs[t];
            const int y = yes_[cell], m = no_[cell];
            if ((y | m) & bit) {
                if ((value == 1 ? y : m) & bit) continue;
                return false;
            }
            trail_.push_back({cell, static_cast<std::uint8_t>(y), static_cast<std::uint8_t>(m)});
            if (value == 1) yes_[cell] = static_cast<std::uint8_t>(y | bit);
            else no_[cell] = static_cast<std::uint8_t>(m | bit);
        }
        if (value == 1 && newly && !unionCells(i, j)) return false;
        push(i);
        push(j);
        return true;
    }

    bool propagate() {
        while (head_ < queue_.size()) {
            const int i = queue_[head_++];
            queued_[i] = 0;
            for (int d = 0; d < 4; ++d) {
                const int j = i + dirs_[d];
                if (b_.obst[j]) continue;
                const int bit = 1 << d, obit = 1 << kOpp[d];
                if ((yes_[i] & bit) && !(yes_[j] & obit) && !setSide(j, kOpp[d], 1)) return false;
                if ((no_[i] & bit) && !(no_[j] & obit) && !setSide(j, kOpp[d], 2)) return false;
            }
            int y = yes_[i], m = no_[i];
            if (pop4(y) > 2 || pop4(kAll & ~(y | m)) + pop4(y) < 2) return false;
            const int poss = kAll & ~m;
            if (y != poss && pop4(poss) == 2) {
                for (int d = 0; d < 4; ++d)
                    if ((poss & (1 << d)) && !(y & (1 << d)) && !setSide(i, d, 1)) return false;
                y = yes_[i];
            }
            if (m != (kAll ^ y) && pop4(y) == 2) {
                for (int d = 0; d < 4; ++d)
                    if (!(y & (1 << d)) && !(m & (1 << d)) && !setSide(i, d, 2)) return false;
            }
        }
        return true;
    }

    struct Snapshot { std::size_t trail, uf; };

    Snapshot snapshot() const { return {trail_.size(), ufTrail_.size()}; }

    void rollback(Snapshot s) {
        while (trail_.size() > s.trail) {
            const Change ch = trail_.back();
            trail_.pop_back();
            yes_[ch.cell] = ch.yes;
            no_[ch.cell] = ch.no;
        }
        while (ufTrail_.size() > s.uf) {
            const Merge mg = ufTrail_.back();
            ufTrail_.pop_back();
            if (mg.child >= 0) {
                size_[parent_[mg.child]] = mg.parentSize;
                parent_[mg.child] = mg.child;
            }
        }
        queue_.clear();
        head_ = 0;
        std::fill(queued_.begin(), queued_.end(), std::uint8_t{0});
    }

    bool initial() {
        for (const auto& cell : cells_) {
            const int i = cell.index;
            const int k = b_.known[i];
            for (int d = 0; d < 4; ++d) {
                if (b_.obst[i + dirs_[d]]) {
                    if (!setSide(i, d, 2)) return false;
                } else if (k) {
                    if (!setSide(i, d, (k & (1 << d)) ? 1 : 2)) return false;
                }
            }
        }
        return propagate();
    }

    void search(const std::vector<std::pair<int, int>>& edges, std::size_t pos, std::int64_t& total) {
        while (pos < edges.size() && ((yes_[edges[pos].first] | no_[edges[pos].first]) & (1 << edges[pos].second))) ++pos;
        if (pos == edges.size()) {
            total += printTime();
            return;
        }
        const auto [i, d] = edges[pos];
        for (int value = 1; value <= 2; ++value) {
            const Snapshot s = snapshot();
            if (setSide(i, d, value) && propagate()) search(edges, pos + 1, total);
            rollback(s);
        }
    }

    std::int64_t printTime() const {
        std::int64_t total = 0;
        for (const auto& cell : cells_) total += cost(yes_[cell.index]) * (1 + cell.row + 1000LL * cell.col);
        return total;
    }
};

}  // namespace

std::int64_t part2(const Input& b) { return LoopSearch(b).solve(); }

}  // namespace day09
