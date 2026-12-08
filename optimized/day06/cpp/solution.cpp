// Day 6 (optimized set).
//  * parse: one pass over the bytes, a running "current line head"; every number after the dash is a wire
//    head <-> number, appended to both fixed 4-slot adjacency rows (a duplicate wire is detected with one 64-bit
//    SWAR compare of the 4 slots).
//  * part 1: no BFS. From a corner A (degree 2) walk the main diagonal using only local structure: the next
//    diagonal light after P -> Q is the common neighbour (other than Q) of Q's two neighbours that are not
//    adjacent to P. After n/2 steps the walk is at the centre (n odd).
//  * part 2: no BFS either. Row 0 is the border walk A -> adjacent corner; every following cell is "the neighbour
//    of the cell above that is not its left / right / upper neighbour". Coordinates are recorded only until the
//    four lights we need (anchors 1, 2, 3 and the target) are placed; then the 8 symmetries are tried as in the
//    baseline.
#include "solution.hpp"

#include <bit>
#include <immintrin.h>
#include <charconv>
#include <cstring>
#include <memory>
#include <stdexcept>

namespace day06 {

namespace {

inline std::uint64_t row64(const std::uint16_t* adj, int id) {
    std::uint64_t r;
    std::memcpy(&r, adj + 4 * id, 8);
    return r;
}

// Does the 4-slot row contain v? (SWAR: zero 16-bit lane in row ^ broadcast(v))
inline bool rowHas(std::uint64_t row, unsigned v) {
    const std::uint64_t x = row ^ (0x0001000100010001ull * v);
    return ((x - 0x0001000100010001ull) & ~x & 0x8000800080008000ull) != 0;
}


int findCorner(const Graph& g) {
    for (int id = 0; id < g.capacity; ++id)
        if (g.deg[id] == 2) return id;
    throw std::runtime_error("no corner");
}

inline const std::uint16_t* nb(const Graph& g, int id) { return g.adj.data() + 4 * id; }

inline bool adjacent(const Graph& g, int a, int b) { return rowHas(row64(g.adj.data(), a), static_cast<unsigned>(b)); }

// The common neighbour of a and b other than `except`.
int commonExcept(const Graph& g, int a, int b, int except) {
    const std::uint64_t rb = row64(g.adj.data(), b);
    const std::uint16_t* na = nb(g, a);
    for (int k = 0; k < g.deg[a]; ++k)
        if (na[k] != except && rowHas(rb, na[k])) return na[k];
    throw std::runtime_error("not a grid");
}

// 64-bit mask of the non-digit bytes in p[0..63].
inline std::uint64_t separators(const char* p) {
#if defined(__AVX512BW__)
    const __m512i v = _mm512_sub_epi8(_mm512_loadu_si512(p), _mm512_set1_epi8('0'));
    return _mm512_cmpgt_epu8_mask(v, _mm512_set1_epi8(9));
#else
    std::uint64_t m = 0;
    for (int i = 0; i < 64; ++i) m |= static_cast<std::uint64_t>(static_cast<unsigned char>(p[i]) - 48u > 9u) << i;
    return m;
#endif
}

// The number whose len (1..8) digits end right before byte 8 of w (w = the 8 bytes before its separator).
inline std::uint32_t number(std::uint64_t w, std::size_t len) {
    std::uint64_t x = (w & 0x0F0F0F0F0F0F0F0Full) & (~0ull << (64 - 8 * len));  // digits, leading bytes zeroed
    x = x * 10 + (x >> 8);
    x = ((x & 0x00FF00FF00FF00FFull) * (1 + (100ull << 16))) >> 16;
    x = ((x & 0x0000FFFF0000FFFFull) * (1 + (10000ull << 32))) >> 32;
    return static_cast<std::uint32_t>(x);
}

int isqrt(int v) {
    int n = 0;
    while ((n + 1) * (n + 1) <= v) ++n;
    return n;
}

}  // namespace

// Three passes, none of which has a long dependency chain:
//  1. tokens: a 64-byte separator bitmask (AVX-512 compare) gives every number's end; a number is converted from
//     the 8 bytes before its separator with SWAR, and the separator says whether it is a line head ('-') or a
//     neighbour. Wires are appended branch-free to two 16-bit edge arrays (the store index advances only for
//     neighbours). A byte-by-byte parser is ~2x slower here: "where does the next number start" is a serial chain.
//  2. adjacency: deg[a]++ / deg[b]++ with fixed 4-slot rows, no duplicate test.
//  3. validation: a complete n x n grid has exactly 2n(n-1) distinct wires, so if the wire count matches and no
//     light has more than 4, there were no duplicates. Otherwise the slow path rebuilds with a per-wire
//     duplicate test (handles inputs that list some wires at both ends).
Input parse(std::string_view text) {
    const char* base = text.data();
    const std::size_t n = text.size();
    std::unique_ptr<std::uint16_t[]> ea(new std::uint16_t[n / 2 + 2]), eb(new std::uint16_t[n / 2 + 2]);
    std::size_t edges = 0;
    unsigned head = 0, maxId = 0;
    std::size_t prev = static_cast<std::size_t>(-1);  // position of the previous separator
    auto emit = [&](std::size_t sep) {
        const std::size_t len = sep - prev - 1;
        prev = sep;
        if (len == 0) [[unlikely]] return;  // two separators in a row
        if (len > 5) [[unlikely]] throw std::runtime_error("light id too large");
        std::uint64_t w;
        if (sep >= 8) [[likely]] std::memcpy(&w, base + sep - 8, 8);
        else {
            w = 0;
            std::memcpy(reinterpret_cast<char*>(&w) + 8 - sep, base, sep);
        }
        const unsigned v = number(w, len);
        const bool isHead = sep < n && base[sep] == '-';
        maxId = v > maxId ? v : maxId;
        ea[edges] = static_cast<std::uint16_t>(head);
        eb[edges] = static_cast<std::uint16_t>(v);
        edges += !isHead;
        head = isHead ? v : head;
    };
    std::size_t blk = 0;
    for (; blk + 64 <= n; blk += 64)
        for (std::uint64_t m = separators(base + blk); m; m &= m - 1) emit(blk + static_cast<std::size_t>(std::countr_zero(m)));
    if (blk < n) {
        char buf[64];
        std::memset(buf, '\n', 64);
        std::memcpy(buf, base + blk, n - blk);
        for (std::uint64_t m = separators(buf) & ((1ull << (n - blk)) - 1); m; m &= m - 1)
            emit(blk + static_cast<std::size_t>(std::countr_zero(m)));
    }
    if (prev + 1 < n) emit(n);  // the text does not end with a separator
    if (maxId >= kNone) throw std::runtime_error("light id too large");

    Graph g;
    g.capacity = static_cast<int>(maxId) + 1;
    g.adj.assign(static_cast<std::size_t>(g.capacity) * 4, kNone);
    g.deg.assign(g.capacity, 0);
    std::uint16_t* adj = g.adj.data();
    std::uint16_t* deg = g.deg.data();
    unsigned over = 0;
    for (std::size_t i = 0; i < edges; ++i) {
        const unsigned a = ea[i], b = eb[i];
        const unsigned da = deg[a], db = deg[b];
        adj[4 * a + (da & 3)] = static_cast<std::uint16_t>(b);
        deg[a] = static_cast<std::uint16_t>(da + 1);
        const unsigned db2 = deg[b];  // == db unless a == b
        adj[4 * b + (db2 & 3)] = static_cast<std::uint16_t>(a);
        deg[b] = static_cast<std::uint16_t>(db2 + 1);
        over |= da | db;
    }
    int lights = 0;
    for (int id = 0; id < g.capacity; ++id) lights += deg[id] != 0;
    g.lights = lights;
    const int side = isqrt(lights);
    if (side * side == lights && (over >> 2) == 0 && edges == static_cast<std::size_t>(2 * side * (side - 1)))
        [[likely]] return g;
    // slow path: duplicates (or not a grid at all)
    std::fill(g.adj.begin(), g.adj.end(), kNone);
    std::fill(g.deg.begin(), g.deg.end(), 0);
    for (std::size_t i = 0; i < edges; ++i) {
        const unsigned a = ea[i], b = eb[i];
        if (a == b || rowHas(row64(adj, static_cast<int>(a)), b)) continue;
        if (deg[a] >= 4 || deg[b] >= 4) throw std::runtime_error("not a grid: more than 4 wires");
        adj[4 * a + deg[a]++] = static_cast<std::uint16_t>(b);
        adj[4 * b + deg[b]++] = static_cast<std::uint16_t>(a);
    }
    return g;
}

std::int64_t part1(const Input& g) {
    const int n = isqrt(g.lights);
    if (n * n != g.lights || n % 2 == 0) throw std::runtime_error("expected an odd square");
    if (n == 1) {
        for (int id = 0; id < g.capacity; ++id)
            if (g.deg[id]) return id;
    }
    int p = findCorner(g);
    const std::uint16_t* na = nb(g, p);
    int q = commonExcept(g, na[0], na[1], p);
    for (int step = 1; step < n / 2; ++step) {
        // q's neighbours that are not adjacent to p lead to the next diagonal cell
        int fresh[2], k = 0;
        const std::uint16_t* nq = nb(g, q);
        for (int i = 0; i < 4; ++i)
            if (nq[i] != kNone && !adjacent(g, nq[i], p)) fresh[k++] = nq[i];
        const int next = commonExcept(g, fresh[0], fresh[1], q);
        p = q;
        q = next;
    }
    return q;
}

Point place(const Graph& g, std::span<const Anchor> anchorList, int id) {
    const int n = isqrt(g.lights);
    std::vector<int> want;
    for (const auto& a : anchorList) want.push_back(a.id);
    want.push_back(id);
    for (int w : want)
        if (w >= g.capacity || g.deg[w] == 0) throw std::runtime_error("unknown light");
    std::vector<std::int16_t> rowOf(g.capacity, -1), colOf(g.capacity, -1);
    std::vector<std::uint16_t> prev(n), cur(n);
    auto allPlaced = [&] {
        for (int w : want)
            if (rowOf[w] < 0) return false;
        return true;
    };
    // row 0: border walk from a corner to the adjacent corner
    cur[0] = static_cast<std::uint16_t>(findCorner(g));
    if (n > 1) {
        cur[1] = nb(g, cur[0])[0];
        for (int c = 2; c < n; ++c) {
            const std::uint16_t* nx = nb(g, cur[c - 1]);
            int nextId = -1;
            for (int k = 0; k < 4; ++k)
                if (nx[k] != kNone && nx[k] != cur[c - 2] && g.deg[nx[k]] < 4) nextId = nx[k];
            cur[c] = static_cast<std::uint16_t>(nextId);
        }
    }
    for (int c = 0; c < n; ++c) rowOf[cur[c]] = 0, colOf[cur[c]] = static_cast<std::int16_t>(c);
    for (int r = 1; r < n && !allPlaced(); ++r) {
        std::swap(prev, cur);
        for (int c = 0; c < n; ++c) {
            const unsigned u = prev[c];
            const unsigned left = c > 0 ? prev[c - 1] : kNone, right = c + 1 < n ? prev[c + 1] : kNone;
            const unsigned up = r > 1 ? cur[c] : kNone;  // cur still holds row r-2
            const std::uint16_t* nu = nb(g, static_cast<int>(u));
            unsigned down = kNone;
            for (int k = 0; k < 4; ++k) {
                const unsigned w = nu[k];
                if (w != kNone && w != left && w != right && w != up) down = w;
            }
            cur[c] = static_cast<std::uint16_t>(down);
        }
        for (int c = 0; c < n; ++c) rowOf[cur[c]] = static_cast<std::int16_t>(r), colOf[cur[c]] = static_cast<std::int16_t>(c);
    }

    struct Orientation {
        bool swap;
        int sx, sy;
    };
    static constexpr Orientation orientations[8] = {{false, 1, 1}, {false, 1, -1}, {false, -1, 1}, {false, -1, -1},
                                                    {true, 1, 1},  {true, 1, -1},  {true, -1, 1},  {true, -1, -1}};
    const Anchor& origin = anchorList[0];
    auto offset = [&](const Orientation& o, int light) {
        const std::int64_t dr = rowOf[light] - rowOf[origin.id], dc = colOf[light] - colOf[origin.id];
        return o.swap ? Point{o.sx * dc, o.sy * dr} : Point{o.sx * dr, o.sy * dc};
    };
    for (const auto& o : orientations) {
        const Point u = offset(o, anchorList[1].id);
        const Point d{anchorList[1].x - origin.x, anchorList[1].y - origin.y};
        const std::int64_t spacing = u.x != 0 ? d.x / u.x : (u.y != 0 ? d.y / u.y : 0);
        if (spacing <= 0) continue;
        bool fits = true;
        for (const auto& a : anchorList) {
            const Point q = offset(o, a.id);
            fits &= origin.x + spacing * q.x == a.x && origin.y + spacing * q.y == a.y;
        }
        if (!fits) continue;
        const Point t = offset(o, id);
        return {origin.x + spacing * t.x, origin.y + spacing * t.y};
    }
    throw std::runtime_error("no orientation matches the anchors");
}

std::string part2(const Input& input) {
    const Point p = place(input, anchors, targetId);
    char buf[48];
    char* e = std::to_chars(buf, buf + 24, p.x).ptr;
    *e++ = ',';
    e = std::to_chars(e, buf + 48, p.y).ptr;
    return std::string(buf, e);
}

}  // namespace day06
