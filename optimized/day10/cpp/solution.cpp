// Day 10 (optimized set).
// Part 1: every robot sits alone in its own walled-off maze, so the robot -> shelter assignment falls apart into
//   one choice per maze: the BFS distance from the robot to the nearest shelter of its component (validated; regions
//   where two robots share a component use the general subset DP).
// Part 2: A* over the joint state (one tile per robot, packed into a 64-bit key) with a bucket queue, an
//   open-addressing hash table and a stronger heuristic than the baseline for large mazes:
//   * pairs where one maze fits a 64-tile bounding box: exact pair distances from a layered reverse BFS in the pair's
//     product space, with the small maze's tiles as one 64-bit set per tile of the other maze;
//   * large pairs whose mazes are trees with one shelter: the shortest common supersequence (SCS) of the two robots'
//     direction strings to their shelters. In a tree the robot must cross every edge of its unique path, the last
//     crossings in path order, so every broadcast sequence contains both path strings as subsequences: SCS is a
//     consistent lower bound (460 vs the true 475 for my 2-robot region, vs 340 for the single-robot bound). The
//     SCS table is filled lazily, one row (all tiles of the second maze) per tile of the first maze that A* touches.
#include "solution.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <deque>
#include <limits>
#include <memory>
#include <stdexcept>
#include <unordered_map>

namespace day10 {

namespace {

constexpr std::uint16_t kNone = 0xFFFF;
constexpr std::size_t kMaxPairs = 16;

// ---------------------------------------------------------------------------------------------- parse helpers

void addRegion(Input& out, const std::vector<std::string_view>& rows) {
    if (rows.empty()) return;
    Region r;
    r.height = static_cast<int>(rows.size());
    for (auto row : rows) r.width = std::max(r.width, static_cast<int>(row.size()));
    r.stride = r.width + 2;
    const std::size_t n = static_cast<std::size_t>(r.stride) * (r.height + 2);
    r.open.assign(n, 0);
    r.shelter.assign(n, 0);
    for (int y = 0; y < r.height; ++y) {
        const auto row = rows[y];
        std::uint8_t* o = r.open.data() + (y + 1) * r.stride + 1;
        for (std::size_t x = 0; x < row.size(); ++x) {
            const char ch = row[x];
            o[x] = ch != '#';
            if (ch == 'S') r.shelter[(y + 1) * r.stride + 1 + x] = 1;
            if (ch == '@') r.robots.push_back(static_cast<std::int32_t>((y + 1) * r.stride + 1 + x));
        }
    }
    out.push_back(std::move(r));
}

// ---------------------------------------------------------------------------------------------- general fallback

// Baseline method for regions where two robots share a component (not in my input): per-robot BFS distances and
// the minimum assignment by a DP over subsets of shelters (collisions ignored, as in the baseline).
}  // namespace

std::int64_t regionCostGeneric(const Region& r) {
    std::vector<std::int32_t> shelters;
    for (std::size_t i = 0; i < r.shelter.size(); ++i)
        if (r.shelter[i]) shelters.push_back(static_cast<std::int32_t>(i));
    const int s = static_cast<int>(shelters.size()), k = static_cast<int>(r.robots.size());
    const int delta[4] = {-r.stride, r.stride, -1, 1};
    std::vector<std::vector<int>> cost(k, std::vector<int>(s, std::numeric_limits<int>::max()));
    std::vector<int> dist(r.open.size());
    for (int i = 0; i < k; ++i) {
        std::ranges::fill(dist, -1);
        std::vector<int> q{r.robots[i]};
        dist[r.robots[i]] = 0;
        for (std::size_t h = 0; h < q.size(); ++h)
            for (int d : delta)
                if (const int n = q[h] + d; r.open[n] && dist[n] < 0) dist[n] = dist[q[h]] + 1, q.push_back(n);
        for (int j = 0; j < s; ++j)
            if (dist[shelters[j]] >= 0) cost[i][j] = dist[shelters[j]];
    }
    constexpr auto none = std::numeric_limits<std::int64_t>::max();
    std::vector<std::int64_t> best(std::size_t{1} << s, none);
    best[0] = 0;
    std::int64_t result = none;
    for (std::size_t m = 0; m < best.size(); ++m) {
        if (best[m] == none) continue;
        const int i = std::popcount(m);
        if (i == k) { result = std::min(result, best[m]); continue; }
        for (int j = 0; j < s; ++j)
            if (!(m >> j & 1) && cost[i][j] != std::numeric_limits<int>::max())
                best[m | std::size_t{1} << j] = std::min(best[m | std::size_t{1} << j], best[m] + cost[i][j]);
    }
    return result;
}

namespace {

// ---------------------------------------------------------------------------------------------- mazes

struct Maze {
    int n = 0, start = 0;
    bool scsOk = false;              // tree with exactly one shelter
    std::vector<std::uint16_t> mv;   // mv[x*4+d]: tile after moving in direction d (x itself if blocked)
    std::vector<std::uint16_t> d1;   // distance to the nearest shelter (single robot)
    // bounding box as a 64-bit set (only if box <= 64 tiles): bit[x], cells that can move in d, bit shift of d
    bool boxOk = false;
    std::vector<std::uint8_t> bit;
    std::uint64_t cells = 0, goals = 0;
    std::array<std::uint64_t, 4> can{};
    std::array<int, 4> delta{};
    // tree path data (scsOk): rev[t] = direction of the (t+1)-th last move of the robot's path, jlen[x] = length of
    // the remaining path from the tile where x's own path to the shelter joins the robot's start path
    std::vector<std::uint8_t> rev;
    std::vector<std::uint16_t> jlen;
};

// Builds the maze of every robot; returns false if two robots share a component. Local tile order = BFS order from
// the shelters, so parents come first.
bool buildMazes(const Region& r, std::vector<Maze>& out) {
    const int delta[4] = {-r.stride, r.stride, -1, 1};
    std::vector<std::int32_t> owner(r.open.size(), -1), loc(r.open.size(), -1);
    std::vector<std::int32_t> comp, order, par;
    std::vector<std::uint8_t> pdir;
    for (std::size_t k = 0; k < r.robots.size(); ++k) {
        const int robot = r.robots[k];
        if (owner[robot] >= 0) return false;
        comp.assign(1, robot);
        owner[robot] = static_cast<int>(k);
        std::size_t edges2 = 0;
        order.clear();
        for (std::size_t h = 0; h < comp.size(); ++h) {
            const int c = comp[h];
            if (r.shelter[c]) order.push_back(c);
            for (int d : delta) {
                const int nb = c + d;
                edges2 += r.open[nb];
                if (r.open[nb] && owner[nb] < 0) owner[nb] = static_cast<int>(k), comp.push_back(nb);
            }
        }
        if (order.empty()) throw std::runtime_error("a robot cannot reach any shelter");
        Maze m;
        m.n = static_cast<int>(comp.size());
        if (m.n > 0xFFFF) return false;
        m.scsOk = order.size() == 1 && edges2 / 2 + 1 == comp.size();
        m.d1.assign(m.n, 0);
        par.assign(m.n, -1);
        pdir.assign(m.n, 0);
        for (std::size_t i = 0; i < order.size(); ++i) loc[order[i]] = static_cast<int>(i);
        for (std::size_t h = 0; h < order.size(); ++h) {  // BFS from the shelters (reverse moves = grid neighbours)
            const int c = order[h], x = static_cast<int>(h);
            for (int d = 0; d < 4; ++d) {
                const int nb = c + delta[d];
                if (!r.open[nb] || loc[nb] >= 0) continue;
                const int y = static_cast<int>(order.size());
                loc[nb] = y;
                order.push_back(nb);
                m.d1[y] = static_cast<std::uint16_t>(m.d1[x] + 1);
                par[y] = x;
                pdir[y] = static_cast<std::uint8_t>(d ^ 1);  // from nb back to c
            }
        }
        m.start = loc[robot];
        m.mv.resize(4 * m.n);
        for (int x = 0; x < m.n; ++x)
            for (int d = 0; d < 4; ++d) {
                const int nb = order[x] + delta[d];
                m.mv[x * 4 + d] = static_cast<std::uint16_t>(r.open[nb] ? loc[nb] : x);
            }
        int minR = 1 << 30, maxR = -1, minC = 1 << 30, maxC = -1;
        if (m.n <= 64)
            for (int c : comp) {
                minR = std::min(minR, c / r.stride), maxR = std::max(maxR, c / r.stride);
                minC = std::min(minC, c % r.stride), maxC = std::max(maxC, c % r.stride);
            }
        const int bw = maxC - minC + 1, bh = maxR - minR + 1;
        if (m.n <= 64 && bw * bh <= 64) {
            m.boxOk = true;
            m.bit.resize(m.n);
            m.delta = {-bw, bw, -1, 1};
            for (int x = 0; x < m.n; ++x) {
                const int b = (order[x] / r.stride - minR) * bw + order[x] % r.stride - minC;
                m.bit[x] = static_cast<std::uint8_t>(b);
                m.cells |= std::uint64_t{1} << b;
                if (m.d1[x] == 0) m.goals |= std::uint64_t{1} << b;
                for (int d = 0; d < 4; ++d)
                    if (m.mv[x * 4 + d] != x) m.can[d] |= std::uint64_t{1} << b;
            }
        }
        if (m.scsOk) {
            const int len = m.d1[m.start];
            m.rev.resize(len);
            std::vector<std::uint8_t> onPath(m.n, 0);
            for (int c = m.start; c >= 0; c = par[c]) {
                onPath[c] = 1;
                if (m.d1[c] > 0) m.rev[m.d1[c] - 1] = pdir[c];
            }
            m.jlen.resize(m.n);
            for (int x = 0; x < m.n; ++x) m.jlen[x] = onPath[x] ? m.d1[x] : m.jlen[par[x]];
        }
        for (int c : order) loc[c] = -1;
        out.push_back(std::move(m));
    }
    return true;
}

// ---------------------------------------------------------------------------------------------- pair heuristics

// Exact remaining distance of robots a and b alone for every pair state, table[x*64 + b.bit[y]]: reverse BFS in
// layers, the set of b positions for every a tile is one 64-bit mask; a predecessor step of b is a shift plus masks.
std::vector<std::uint16_t> exactPair(const Maze& a, const Maze& b) {
    std::vector<std::uint16_t> dist(static_cast<std::size_t>(a.n) * 64, kNone);
    std::vector<std::uint64_t> seen(a.n, 0), front(a.n, 0), next(a.n);
    for (int x = 0; x < a.n && a.d1[x] == 0; ++x) seen[x] = front[x] = b.goals;
    std::array<std::uint64_t, 4> stay{};
    for (int d = 0; d < 4; ++d) stay[d] = b.cells & ~b.can[d];
    for (std::uint16_t level = 0;; ++level) {
        bool any = false;
        for (int x = 0; x < a.n; ++x)
            for (std::uint64_t m = front[x]; m; m &= m - 1) dist[x * 64 + std::countr_zero(m)] = level;
        std::ranges::fill(next, 0);
        for (int d = 0; d < 4; ++d) {
            const int sh = b.delta[d];
            const std::uint64_t can = b.can[d], st = stay[d];
            const std::uint16_t* mv = a.mv.data() + d;
            for (int px = 0; px < a.n; ++px) {
                const std::uint64_t m = front[mv[px * 4]];
                const std::uint64_t moved = sh > 0 ? m >> sh : m << -sh;
                next[px] |= (moved & can) | (m & st);
            }
        }
        for (int x = 0; x < a.n; ++x) {
            next[x] &= ~seen[x];
            seen[x] |= next[x];
            any |= next[x] != 0;
        }
        if (!any) break;
        std::swap(front, next);
    }
    return dist;
}

// Bit-parallel LCS (Allison-Dix / Hyyrö) of b's reversed path string against every prefix of a's reversed path
// string; zeros[t*w + k] = zero bits of row t below word k, so lcs(t, len) = zeros below bit len of row t.
struct PathScs {
    int words = 0;
    std::vector<std::uint64_t> rows;
    std::vector<std::uint16_t> zeros;

    PathScs(const Maze& a, const Maze& b) {
        const int nb = static_cast<int>(b.rev.size());
        words = nb / 64 + 1;
        std::array<std::vector<std::uint64_t>, 4> match;
        for (auto& v : match) v.assign(words, 0);
        for (int j = 0; j < nb; ++j) match[b.rev[j]][j >> 6] |= std::uint64_t{1} << (j & 63);
        const int na = static_cast<int>(a.rev.size());
        rows.assign(static_cast<std::size_t>(na + 1) * words, ~std::uint64_t{0});
        zeros.assign(static_cast<std::size_t>(na + 1) * (words + 1), 0);
        for (int t = 0; t <= na; ++t) {
            std::uint64_t* v = rows.data() + static_cast<std::size_t>(t) * words;
            if (t > 0) {
                const std::uint64_t* prev = v - words;
                const auto& mt = match[a.rev[t - 1]];
                std::uint64_t carry = 0;  // multi-word V + U with carry
                for (int k = 0; k < words; ++k) {
                    const std::uint64_t u = prev[k] & mt[k];
                    const std::uint64_t s1 = prev[k] + u, s2 = s1 + carry;
                    carry = static_cast<std::uint64_t>(s1 < u) | static_cast<std::uint64_t>(s2 < s1);
                    v[k] = s2 | (prev[k] & ~u);
                }
            }
            std::uint16_t* z = zeros.data() + static_cast<std::size_t>(t) * (words + 1);
            for (int k = 0; k < words; ++k) z[k + 1] = static_cast<std::uint16_t>(z[k] + std::popcount(~v[k]));
        }
    }

    int lcs(int t, int len) const {
        const std::uint64_t* v = rows.data() + static_cast<std::size_t>(t) * words;
        const std::uint16_t* z = zeros.data() + static_cast<std::size_t>(t) * (words + 1);
        const int k = len >> 6, rem = len & 63;
        return z[k] + (rem ? std::popcount(~v[k] & ((std::uint64_t{1} << rem) - 1)) : 0);
    }
};

struct Pair {
    int i, j;                          // exact: i = row maze, j = 64-bit box maze; scs: rows of i, string of j
    bool exact;
    std::vector<std::uint16_t> table;  // exact table
    std::unique_ptr<PathScs> scs;
};

// ---------------------------------------------------------------------------------------------- A*

struct StateTable {  // open addressing: 64-bit key -> g (kNone = empty slot); key and g share one 16-byte slot
    struct Slot {
        std::uint64_t key;
        std::uint64_t g;
    };
    std::unique_ptr<Slot[]> slots;
    std::size_t mask = 0, size = 0;
    int shift = 0;

    explicit StateTable(int logCap) { alloc(logCap); }
    void alloc(int logCap) {
        mask = (std::size_t{1} << logCap) - 1;
        shift = 64 - logCap;
        slots = std::make_unique_for_overwrite<Slot[]>(mask + 1);
        for (std::size_t i = 0; i <= mask; ++i) slots[i].g = kNone;
        size = 0;
    }
    std::size_t home(std::uint64_t key) const { return (key * 0x9E3779B97F4A7C15ull) >> shift; }
    void prefetch(std::uint64_t key) const { __builtin_prefetch(&slots[home(key)]); }
    Slot& find(std::uint64_t key) const {
        std::size_t i = home(key);
        while (slots[i].g != kNone && slots[i].key != key) i = (i + 1) & mask;
        return slots[i];
    }
    void grow() {
        auto old = std::move(slots);
        const std::size_t oldCap = mask + 1;
        alloc(64 - shift + 2);
        for (std::size_t i = 0; i < oldCap; ++i)
            if (old[i].g != kNone) find(old[i].key) = old[i], ++size;
    }
};

struct Entry {
    std::uint64_t key;
    std::uint32_t g;
};

}  // namespace

// ---------------------------------------------------------------------------------------------- parse

Input parse(std::string_view text) {
    Input out;
    std::vector<std::string_view> rows;
    std::size_t pos = 0;
    while (pos < text.size()) {
        const void* nl = std::memchr(text.data() + pos, '\n', text.size() - pos);
        std::size_t end = nl ? static_cast<const char*>(nl) - text.data() : text.size();
        std::string_view line = text.substr(pos, end - pos);
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) line.remove_suffix(1);
        if (line.empty()) {
            addRegion(out, rows);
            rows.clear();
        } else {
            rows.push_back(line);
        }
        pos = end + 1;
    }
    addRegion(out, rows);
    return out;
}

// ---------------------------------------------------------------------------------------------- part 1

std::int64_t regionCost(const Region& r) {
    const int delta[4] = {-r.stride, r.stride, -1, 1};
    const std::size_t n = r.open.size();
    // seen = 1 for walls / border and visited tiles, so the BFS below can push without branches
    auto seen = std::make_unique_for_overwrite<std::uint8_t[]>(n);
    for (std::size_t i = 0; i < n; ++i) seen[i] = r.open[i] ^ 1;
    auto queue = std::make_unique_for_overwrite<std::int32_t[]>(n);
    std::int64_t total = 0;
    for (const int robot : r.robots) {
        if (seen[robot]) return regionCostGeneric(r);  // reached from another robot: shared component
        seen[robot] = 1;
        queue[0] = robot;
        std::size_t head = 0, tail = 1;
        int nearest = -1;
        for (int depth = 0; head < tail; ++depth) {
            const std::size_t end = tail;
            for (; head < end; ++head) {
                const int c = queue[head];
                if (r.shelter[c] && nearest < 0) nearest = depth;
                for (int d : delta) {
                    const int nb = c + d;
                    queue[tail] = nb;
                    tail += seen[nb] ^ 1;
                    seen[nb] = 1;
                }
            }
        }
        if (nearest < 0) return regionCostGeneric(r);
        total += nearest;
    }
    return total;
}

std::int64_t part1(const Input& input) {
    std::int64_t product = 1;
    for (const auto& r : input) product *= regionCost(r);
    return product;
}

// ---------------------------------------------------------------------------------------------- part 2

std::int64_t broadcastCost(const Region& r, bool useExact) {
    std::vector<Maze> ms;
    if (!buildMazes(r, ms)) return broadcastCostGeneric(r);
    const int k = static_cast<int>(ms.size());
    if (k == 0) return 0;
    if (k > 64) return broadcastCostGeneric(r);
    std::array<int, 64> shift{};
    std::array<std::uint64_t, 64> fieldMask{};
    int bits = 0;
    for (int i = 0; i < k; ++i) {
        const int w = std::max(1, static_cast<int>(std::bit_width(static_cast<unsigned>(ms[i].n - 1))));
        shift[i] = bits;
        fieldMask[i] = (std::uint64_t{1} << w) - 1;
        bits += w;
    }
    if (bits > 64) return broadcastCostGeneric(r);

    std::vector<Pair> pairs;
    for (int i = 0; i < k; ++i)
        for (int j = i + 1; j < k; ++j) {
            Pair p{i, j, false, {}, {}};
            if (useExact && (ms[i].boxOk || ms[j].boxOk)) {
                p.exact = true;
                if (!ms[j].boxOk || (ms[i].boxOk && ms[i].n > ms[j].n)) std::swap(p.i, p.j);
                p.table = exactPair(ms[p.i], ms[p.j]);
            } else if (ms[i].scsOk && ms[j].scsOk) {
                p.scs = std::make_unique<PathScs>(ms[i], ms[j]);
            } else {
                continue;
            }
            pairs.push_back(std::move(p));
        }
    // keep the kMaxPairs pairs with the largest bound at the start: with 12 robots (66 pairs) the strongest 16 prune
    // almost as well as all of them (853 vs 811 expansions) at a quarter of the cost per state
    const auto startBound = [&](const Pair& p) {
        const Maze &a = ms[p.i], &b = ms[p.j];
        if (p.exact) return static_cast<int>(p.table[a.start * 64 + b.bit[b.start]]);
        const int la = a.jlen[a.start], lb = b.jlen[b.start];
        return la + lb - p.scs->lcs(la, lb);
    };
    if (pairs.size() > kMaxPairs) {
        std::vector<std::pair<int, std::size_t>> order;
        for (std::size_t q = 0; q < pairs.size(); ++q) order.emplace_back(-startBound(pairs[q]), q);
        std::ranges::sort(order);
        std::vector<Pair> keep;
        for (std::size_t q = 0; q < kMaxPairs; ++q) keep.push_back(std::move(pairs[order[q].second]));
        pairs = std::move(keep);
    }
    std::vector<std::uint8_t> covered(k, 0);
    for (const auto& p : pairs) covered[p.i] = covered[p.j] = 1;
    const bool singles = std::ranges::find(covered, 0) != covered.end();
    // admissible lower bound of the remaining instructions; -1 if some pair can never finish
    const auto h = [&](const std::uint16_t* s) -> int {
        int best = 0;
        if (singles)
            for (int i = 0; i < k; ++i) best = std::max(best, static_cast<int>(ms[i].d1[s[i]]));
        for (const auto& p : pairs) {
            const Maze &a = ms[p.i], &b = ms[p.j];
            const int x = s[p.i], y = s[p.j];
            if (p.exact) {
                const std::uint16_t v = p.table[x * 64 + b.bit[y]];
                if (v == kNone) return -1;
                best = std::max(best, static_cast<int>(v));
            } else {
                const int la = a.jlen[x], lb = b.jlen[y];
                const int v = std::max({la + lb - p.scs->lcs(la, lb), static_cast<int>(a.d1[x]), static_cast<int>(b.d1[y])});
                best = std::max(best, v);
            }
        }
        return best;
    };
    const auto pack = [&](const std::uint16_t* s) {
        std::uint64_t key = 0;
        for (int i = 0; i < k; ++i) key |= static_cast<std::uint64_t>(s[i]) << shift[i];
        return key;
    };
    std::array<std::uint16_t, 64> pos{}, next{};
    for (int i = 0; i < k; ++i) pos[i] = static_cast<std::uint16_t>(ms[i].start);
    const int h0 = h(pos.data());
    if (h0 < 0) throw std::runtime_error("the robots can never all be in shelters at once");

    // A* with a bucket queue over f = g + h (f - h0 is the bucket index, LIFO inside a bucket = deeper first);
    // f of a child is at least f of its parent (pathmax), which keeps the order valid for the junction bound
    int cells = 0;
    for (const auto& m : ms) cells += m.n;
    StateTable seen(std::clamp(static_cast<int>(std::bit_width(static_cast<unsigned>(cells) * 64u)), 10, 16));
    std::vector<std::vector<Entry>> buckets(64);
    const std::uint64_t startKey = pack(pos.data());
    seen.find(startKey) = {startKey, 0};
    seen.size = 1;
    buckets[0].push_back({startKey, 0});
    for (std::size_t f = 0; f < buckets.size(); ++f) {
        while (!buckets[f].empty()) {
            const Entry e = buckets[f].back();
            buckets[f].pop_back();
            if (seen.find(e.key).g < e.g) continue;
            bool done = true;
            for (int i = 0; i < k; ++i) {
                pos[i] = static_cast<std::uint16_t>((e.key >> shift[i]) & fieldMask[i]);
                done &= ms[i].d1[pos[i]] == 0;
            }
            if (done) return e.g;
            const std::uint32_t g1 = e.g + 1;
            std::array<std::uint64_t, 4> keys;
            for (int d = 0; d < 4; ++d) {  // all four successor keys first, so the four table lookups overlap
                std::uint64_t key = 0;
                for (int i = 0; i < k; ++i) key |= static_cast<std::uint64_t>(ms[i].mv[pos[i] * 4 + d]) << shift[i];
                keys[d] = key;
                seen.prefetch(key);
            }
            for (int d = 0; d < 4; ++d) {
                const std::uint64_t key = keys[d];
                auto* slot = &seen.find(key);
                if (slot->g != kNone && slot->g <= g1) continue;
                for (int i = 0; i < k; ++i) next[i] = ms[i].mv[pos[i] * 4 + d];
                const int hv = h(next.data());
                if (hv < 0) continue;
                if (slot->g == kNone) {
                    if (2 * (seen.size + 1) > seen.mask + 1) seen.grow(), slot = &seen.find(key);
                    ++seen.size;
                }
                *slot = {key, g1};
                const std::size_t fb = std::max<std::size_t>(f, g1 + hv - h0);
                if (fb >= buckets.size()) buckets.resize(fb * 2);
                buckets[fb].push_back({key, g1});
            }
        }
    }
    throw std::runtime_error("the robots can never all be in shelters at once");
}

// General path (more than 64 key bits, or two robots in one maze): the baseline's joint search with vector states
// and the single-robot heuristic; two robots in one maze are rejected exactly like the baseline does.
std::int64_t broadcastCostGeneric(const Region& r) {
    std::vector<Maze> ms;
    if (!buildMazes(r, ms)) throw std::runtime_error("two robots share one maze");
    const int k = static_cast<int>(ms.size());
    using State = std::vector<std::uint16_t>;
    struct Hash {
        std::size_t operator()(const State& s) const noexcept {
            std::size_t x = 0;
            for (auto v : s) x = x * 1000003u ^ v;
            return x;
        }
    };
    const auto h = [&](const State& s) {
        int best = 0;
        for (int i = 0; i < k; ++i) best = std::max(best, static_cast<int>(ms[i].d1[s[i]]));
        return best;
    };
    State start(k);
    for (int i = 0; i < k; ++i) start[i] = static_cast<std::uint16_t>(ms[i].start);
    std::unordered_map<State, int, Hash> best{{start, 0}};
    std::vector<std::vector<std::pair<State, int>>> buckets(h(start) + 1);
    buckets[h(start)].push_back({start, 0});
    for (std::size_t f = 0; f < buckets.size(); ++f)
        while (!buckets[f].empty()) {
            auto [s, g] = std::move(buckets[f].back());
            buckets[f].pop_back();
            if (best[s] < g) continue;
            if (h(s) == 0) return g;
            for (int d = 0; d < 4; ++d) {
                State n(k);
                for (int i = 0; i < k; ++i) n[i] = ms[i].mv[s[i] * 4 + d];
                if (auto it = best.find(n); it != best.end() && it->second <= g + 1) continue;
                best[n] = g + 1;
                const std::size_t fb = g + 1 + h(n);
                if (fb >= buckets.size()) buckets.resize(fb + 1);
                buckets[fb].push_back({std::move(n), g + 1});
            }
        }
    throw std::runtime_error("the robots can never all be in shelters at once");
}

std::int64_t part2(const Input& input) {
    std::int64_t product = 1;
    for (const auto& r : input) product *= broadcastCost(r, true);
    return product;
}

}  // namespace day10
