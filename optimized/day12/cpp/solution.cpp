// Day 12: Unfathomable Workshop (optimized set).
//
// Same model as the baseline: every room type gets a symmetric 4x4 door-to-door distance matrix per level (level 0
// by BFS in the mundane diagram, level k from the level k-1 matrices over the n x n grid of sub-blocks, node =
// sub-block + side). What is different is how level k is computed:
//
//  1. Structure once, weights per level. Which door pairs of a sub-block are connected (a 6-bit pattern per room)
//     does not depend on the distances, so every room's graph is built once per pattern vector: one node per doorway
//     between neighbouring sub-blocks ("door point") plus the block's four doors, an edge per connected door pair of
//     a sub-block (weight = matrix entry + 1 for the step through the next doorway; one too many per path,
//     subtracted at the end). Outer doorways other than the middle ones are dropped (triangle inequality), dead ends
//     are peeled off (degree <= 1), chains of degree-2 door points become single edges whose weight is a sum of
//     level k-1 matrix entries (a list of term indices): 688 door points -> about 145 junctions and 236 edges.
//     The connected door pairs of the room (its next pattern) fall out of the same pass.
//  2. Shortest-path trees are reused. Dijkstra runs on the contracted graph only when no tree is known or the old
//     tree fails its certificate: distances along the tree are recomputed with the new weights (one pass in tree
//     order) and every non-tree edge is checked (d[u] + w >= d[v] both ways). A tree that passes is exactly a
//     shortest-path tree, so the result is exact; on the puzzle input every check passes from level 2 on.
//  3. Symmetry: distances are symmetric, so only sources Top, Bottom, Left run (targets > source), only for door pairs
//     the pattern says are connected; the top level needs just root Left -> Right. Rooms not used below the root are
//     never computed.
#include "solution.hpp"

#include <algorithm>
#include <array>
#include <bit>
#include <cstring>
#include <queue>
#include <stdexcept>

namespace day12 {

namespace {

// pair index of door pair (a, b), a != b: (0,1)=0 (0,2)=1 (0,3)=2 (1,2)=3 (1,3)=4 (2,3)=5
constexpr int kPair[4][4] = {{-1, 0, 1, 2}, {0, -1, 3, 4}, {1, 3, -1, 5}, {2, 4, 5, -1}};
constexpr int kDi[4] = {-1, 1, 0, 0}, kDj[4] = {0, 0, -1, 1}, kFacing[4] = {1, 0, 3, 2};

inline bool isSpace(char c) { return c == ' ' || c == '\r' || c == '\t'; }

struct Tree {
    bool valid = false;
    std::vector<std::int32_t> ordV, ordP, ordE;  // nodes in Dijkstra order (without the source), parent, parent edge
    std::vector<std::int32_t> nonTree;           // edges of the component that are not tree edges
};

struct Graph {
    bool built = false;
    std::vector<std::uint8_t> pat;  // patterns of the distinct grid rooms this graph was built for
    int junctions = 0;
    std::array<int, 4> term{}, comp{};
    std::uint8_t outPattern = 0;  // connected door pairs of this room at the level the graph serves
    std::vector<std::int32_t> eu, ev, toff;
    std::vector<std::int64_t> pre;  // prefix sums of the gathered term weights
    std::vector<std::int16_t> terms;
    std::vector<std::int32_t> aoff, anb, aed;
    std::array<Tree, 3> tree;
    std::vector<std::int64_t> w;
};

struct Solver {
    const Input& in;
    int n, nn, R;
    std::vector<std::vector<std::uint8_t>> distinct;  // distinct room indices in each room's grid
    std::vector<Graph> graphs;
    // scratch
    std::vector<std::int8_t> deg;
    std::vector<std::uint8_t> dead;
    std::vector<std::int32_t> jid, stack, jnode;
    std::vector<std::int64_t> dist;
    std::vector<std::uint8_t> isTree;
    using Item = std::pair<std::int64_t, std::int32_t>;
    std::vector<Item> heap;
    std::vector<std::uint64_t> pheap;
    std::vector<std::int32_t> par, ped;

    explicit Solver(const Input& input) : in(input), n(input.n), nn(input.n * input.n), R(input.rooms) {
        distinct.resize(R);
        std::vector<std::uint8_t> seen(R);
        for (int r = 0; r < R; ++r) {
            std::fill(seen.begin(), seen.end(), 0);
            const std::uint8_t* g = &in.names[static_cast<std::size_t>(r) * nn];
            for (int c = 0; c < nn; ++c)
                if (!seen[g[c]]) seen[g[c]] = 1, distinct[r].push_back(g[c]);
        }
        graphs.resize(R);
        initScratch();
    }

    // Level 0: BFS inside the mundane diagram from doors Top, Bottom, Left (targets > source), early exit.
    void mundane(int r, std::int64_t* W, std::uint8_t& pattern) {
        const int s = n + 2, m = n / 2;
        std::vector<std::int32_t> d(s * s);
        std::vector<std::uint8_t> open(s * s, 0);
        const std::uint8_t* o = &in.open[static_cast<std::size_t>(r) * nn];
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) open[(i + 1) * s + j + 1] = o[i * n + j];
        const int door[4] = {1 * s + m + 1, n * s + m + 1, (m + 1) * s + 1, (m + 1) * s + n};
        std::vector<std::int32_t> q(s * s);
        pattern = 0;
        for (int p = 0; p < 6; ++p) W[p] = kInf;
        for (int a = 0; a < 3; ++a) {
            std::fill(d.begin(), d.end(), -1);
            int left = 3 - a;
            d[door[a]] = 0;
            int qh = 0, qt = 0;
            q[qt++] = door[a];
            const int off[4] = {-s, s, -1, 1};
            while (qh < qt && left > 0) {
                const int v = q[qh++];
                for (int b = a + 1; b < 4; ++b)
                    if (door[b] == v && d[v] >= 0 && W[kPair[a][b]] == kInf) W[kPair[a][b]] = d[v], pattern |= 1 << kPair[a][b], --left;
                for (int k = 0; k < 4; ++k) {
                    const int u = v + off[k];
                    if (open[u] && d[u] < 0) d[u] = d[v] + 1, q[qt++] = u;
                }
            }
        }
    }

    // Door points: every doorway between two neighbouring sub-blocks is one node (horizontal ones first, then
    // vertical ones, then the block's own four doors); a sub-block connects the door points of its connected door
    // pairs with an edge of weight "matrix entry + 1" (the +1 is the step through the next doorway; one too many
    // per path, subtracted at the end). Outer doorways other than the four middle ones are dropped: by the triangle
    // inequality of the sub-block's matrix a detour through them is never shorter. Slots nb[6d..6d+cnt[d]) hold
    // the neighbours of door point d and nt the matrix index of the connecting edge.
    std::vector<std::int32_t> nb, dpOf;
    std::vector<std::int16_t> nt;
    std::vector<std::uint8_t> cnt, isTerm;
    std::vector<std::int32_t> fillPos, compOf, scrEu, scrEv, scrToff;
    std::vector<std::int16_t> scrTerms;
    int D = 0, termDp[4] = {};

    void initScratch() {
        const int H = n * (n - 1), m = n / 2;
        D = 2 * H + 4;
        for (int t = 0; t < 4; ++t) termDp[t] = 2 * H + t;
        nb.resize(6 * D), nt.resize(6 * D), cnt.resize(D), isTerm.assign(D, 0), dpOf.resize(4 * nn);
        deg.resize(D), dead.resize(D), jid.resize(D);
        for (int i = 0; i < n; ++i)
            for (int j = 0; j < n; ++j) {
                const int c = i * n + j;
                dpOf[c * 4 + 0] = i > 0 ? H + (i - 1) * n + j : (j == m ? termDp[0] : -1);
                dpOf[c * 4 + 1] = i < n - 1 ? H + i * n + j : (j == m ? termDp[1] : -1);
                dpOf[c * 4 + 2] = j > 0 ? i * (n - 1) + j - 1 : (i == m ? termDp[2] : -1);
                dpOf[c * 4 + 3] = j < n - 1 ? i * (n - 1) + j : (i == m ? termDp[3] : -1);
            }
        for (int t : termDp) isTerm[t] = 1;
        scrEu.reserve(3 * D), scrEv.reserve(3 * D), scrToff.reserve(3 * D + 1), scrTerms.reserve(3 * D);
        jnode.reserve(D), compOf.reserve(D), stack.reserve(8 * D);
    }

    void build(int r, const std::uint8_t* P) {
        Graph& g = graphs[r];
        const std::uint8_t* names = &in.names[static_cast<std::size_t>(r) * nn];
        std::fill(cnt.begin(), cnt.end(), 0);
        for (int c = 0; c < nn; ++c) {
            const int bits = P[names[c]], base = names[c] * 6;
            if (!bits) continue;
            const int* dp = &dpOf[c * 4];
            for (int a = 0; a < 4; ++a)
                for (int b = a + 1; b < 4; ++b) {
                    const int p = kPair[a][b], x = dp[a], y = dp[b];
                    if ((bits >> p & 1) && x >= 0 && y >= 0) {
                        nb[6 * x + cnt[x]] = y, nt[6 * x + cnt[x]++] = static_cast<std::int16_t>(base + p);
                        nb[6 * y + cnt[y]] = x, nt[6 * y + cnt[y]++] = static_cast<std::int16_t>(base + p);
                    }
                }
        }
        // peel dead ends (degree <= 1, not a door of the block)
        stack.clear();
        for (int v = 0; v < D; ++v) {
            deg[v] = static_cast<std::int8_t>(cnt[v]), dead[v] = 0, jid[v] = -1;
            if (cnt[v] <= 1 && !isTerm[v]) stack.push_back(v);
        }
        while (!stack.empty()) {
            const int v = stack.back();
            stack.pop_back();
            if (dead[v]) continue;
            dead[v] = 1;
            for (int k = 0; k < cnt[v]; ++k) {
                const int u = nb[6 * v + k];
                if (!dead[u] && --deg[u] <= 1 && !isTerm[u]) stack.push_back(u);
            }
        }
        // walk the chains outward from the doors: junctions (doors and live door points of degree != 2) get ids in
        // order of discovery, every chain becomes one edge, components are labelled by the first door reaching
        // them. Chain interiors are marked (-2) so each chain is walked once; a direct junction-junction edge is
        // recorded from its lower-id end.
        // built in the solver's scratch vectors, copied out at their exact size
        auto &sEu = scrEu, &sEv = scrEv, &sToff = scrToff;
        auto& sTerms = scrTerms;
        sEu.clear(), sEv.clear(), sToff.clear(), sTerms.clear();
        sToff.push_back(0);
        jnode.clear(), compOf.clear();
        for (int t = 0; t < 4; ++t) {
            if (jid[termDp[t]] >= 0) continue;
            jid[termDp[t]] = static_cast<int>(jnode.size()), jnode.push_back(termDp[t]), compOf.push_back(t);
            for (std::size_t qi = jnode.size() - 1; qi < jnode.size(); ++qi) {
                const int un = jnode[qi], ju = static_cast<int>(qi);
                for (int k0 = 0; k0 < cnt[un]; ++k0) {
                    int cur = nb[6 * un + k0];
                    if (dead[cur] || jid[cur] == -2) continue;  // chain already walked from its other end
                    const std::size_t mark = sTerms.size();
                    sTerms.push_back(nt[6 * un + k0]);
                    int prev = un;
                    bool interior = false;
                    while (jid[cur] == -1 && deg[cur] == 2 && !isTerm[cur]) {
                        jid[cur] = -2, interior = true;
                        int k = 0;
                        while (dead[nb[6 * cur + k]] || nb[6 * cur + k] == prev) ++k;
                        sTerms.push_back(nt[6 * cur + k]);
                        prev = cur, cur = nb[6 * cur + k];
                    }
                    if (jid[cur] < 0)
                        jid[cur] = static_cast<int>(jnode.size()), jnode.push_back(cur), compOf.push_back(t);
                    const int jw = jid[cur];
                    if (jw != ju && (interior || ju < jw)) {
                        sEu.push_back(ju), sEv.push_back(jw);
                        sToff.push_back(static_cast<std::int32_t>(sTerms.size()));
                    } else {
                        sTerms.resize(mark);
                    }
                }
            }
        }
        g.eu.assign(sEu.begin(), sEu.end()), g.ev.assign(sEv.begin(), sEv.end());
        g.toff.assign(sToff.begin(), sToff.end()), g.terms.assign(sTerms.begin(), sTerms.end());
        g.junctions = static_cast<int>(jnode.size());
        for (int t = 0; t < 4; ++t) g.term[t] = jid[termDp[t]], g.comp[t] = compOf[g.term[t]];
        g.outPattern = 0;
        for (int a = 0; a < 4; ++a)
            for (int b = a + 1; b < 4; ++b)
                if (g.comp[a] == g.comp[b]) g.outPattern |= 1 << kPair[a][b];
        const int E = static_cast<int>(g.eu.size()), J = g.junctions;
        g.aoff.assign(J + 1, 0);
        for (int e = 0; e < E; ++e) ++g.aoff[g.eu[e] + 1], ++g.aoff[g.ev[e] + 1];
        for (int v = 0; v < J; ++v) g.aoff[v + 1] += g.aoff[v];
        g.anb.resize(2 * E), g.aed.resize(2 * E);
        fillPos.assign(g.aoff.begin(), g.aoff.end() - 1);
        for (int e = 0; e < E; ++e) {
            g.anb[fillPos[g.eu[e]]] = g.ev[e], g.aed[fillPos[g.eu[e]]++] = e;
            g.anb[fillPos[g.ev[e]]] = g.eu[e], g.aed[fillPos[g.ev[e]]++] = e;
        }
        g.w.resize(E);
        g.pre.resize(g.terms.size() + 1);
        for (auto& t : g.tree) t.valid = false;
        g.pat.clear();
        for (auto q : distinct[r]) g.pat.push_back(P[q]);
        g.built = true;
    }

    // Dijkstra over the contracted graph, recording the shortest-path tree. Heap entries are packed into one
    // 64-bit key (distance << bits | node) when the total edge weight is small enough, else (distance, node) pairs.
    void dijkstra(Graph& g, int s, Tree& t, std::int64_t totalWeight) {
        const int J = g.junctions, E = static_cast<int>(g.eu.size());
        dist.assign(J, kInf);
        t.ordV.clear(), t.ordP.clear(), t.ordE.clear(), t.nonTree.clear();
        t.ordV.reserve(J), t.ordP.reserve(J), t.ordE.reserve(J), t.nonTree.reserve(E);
        par.resize(J), ped.resize(J);
        const int src = g.term[s];
        dist[src] = 0;
        const std::int32_t *aoff = g.aoff.data(), *anb = g.anb.data(), *aed = g.aed.data();
        const std::int64_t* w = g.w.data();
        auto visit = [&](int v, std::int64_t d, auto&& push) {
            if (v != src) t.ordV.push_back(v), t.ordP.push_back(par[v]), t.ordE.push_back(ped[v]);
            for (int k = aoff[v]; k < aoff[v + 1]; ++k) {
                const int u = anb[k], e = aed[k];
                const std::int64_t nd = d + w[e];
                if (nd < dist[u]) dist[u] = nd, par[u] = v, ped[u] = e, push(nd, u);
            }
        };
        const int bits = std::bit_width(static_cast<unsigned>(J));
        if (totalWeight < (std::int64_t{1} << (62 - bits))) {
            std::uint64_t* h = pheap.data();
            if (pheap.size() < static_cast<std::size_t>(2 * E + 2)) pheap.resize(2 * E + 2), h = pheap.data();
            int size = 0;
            const std::uint64_t mask = (std::uint64_t{1} << bits) - 1;
            auto push = [&](std::int64_t d, int v) {
                const std::uint64_t key = static_cast<std::uint64_t>(d) << bits | static_cast<std::uint64_t>(v);
                int i = size++;
                while (i > 0) {
                    const int p = (i - 1) >> 1;
                    if (h[p] <= key) break;
                    h[i] = h[p], i = p;
                }
                h[i] = key;
            };
            push(0, src);
            while (size > 0) {
                const std::uint64_t top = h[0], last = h[--size];
                int i = 0;
                for (;;) {
                    int c = 2 * i + 1;
                    if (c >= size) break;
                    c += (c + 1 < size) & (h[c + 1] < h[c]);
                    if (h[c] >= last) break;
                    h[i] = h[c], i = c;
                }
                h[i] = last;
                const int v = static_cast<int>(top & mask);
                const std::int64_t d = static_cast<std::int64_t>(top >> bits);
                if (d == dist[v]) visit(v, d, push);
            }
        } else {
            heap.clear();
            const auto cmp = [](const Item& a, const Item& b) { return a.first > b.first; };
            auto push = [&](std::int64_t d, int v) {
                heap.push_back({d, v});
                std::push_heap(heap.begin(), heap.end(), cmp);
            };
            push(0, src);
            while (!heap.empty()) {
                std::pop_heap(heap.begin(), heap.end(), cmp);
                const auto [d, v] = heap.back();
                heap.pop_back();
                if (d == dist[v]) visit(v, d, push);
            }
        }
        isTree.assign(E, 0);
        for (int e : t.ordE) isTree[e] = 1;
        for (int e = 0; e < E; ++e)
            if (!isTree[e] && dist[g.eu[e]] < kInf) t.nonTree.push_back(e);
        t.valid = true;
    }

    // distances from door s along the stored tree; false if the certificate fails
    bool evalTree(const Graph& g, int s, const Tree& t) {
        std::int64_t* d = dist.data();
        const std::int64_t* w = g.w.data();
        d[g.term[s]] = 0;
        const int L = static_cast<int>(t.ordV.size());
        const std::int32_t *V = t.ordV.data(), *P = t.ordP.data(), *Ee = t.ordE.data();
        for (int i = 0; i < L; ++i) d[V[i]] = d[P[i]] + w[Ee[i]];
        const std::int32_t *eu = g.eu.data(), *ev = g.ev.data();
        bool ok = true;
        for (int e : t.nonTree) {
            const std::int64_t a = d[eu[e]], b = d[ev[e]], x = w[e];
            ok &= (a + x >= b) & (b + x >= a);
        }
        return ok;
    }

    // level-k matrix of room r into W (6 entries), sources limited by srcMask (bit per door)
    void expand(int r, const std::int64_t* W1, const std::uint8_t* Pprev, std::int64_t* W, std::uint8_t& pattern,
                int srcMask) {
        Graph& g = graphs[r];
        bool same = g.built;
        if (same)
            for (std::size_t i = 0; i < distinct[r].size(); ++i)
                if (g.pat[i] != Pprev[distinct[r][i]]) { same = false; break; }
        if (!same) build(r, Pprev);
        // edge weights: gather the (matrix entry + 1) of every hop, prefix-sum, difference per chain
        const int E = static_cast<int>(g.eu.size()), T = static_cast<int>(g.terms.size());
        const std::int16_t* tm = g.terms.data();
        std::int64_t* pre = g.pre.data();
        pre[0] = 0;
        for (int k = 0; k < T; ++k) pre[k + 1] = pre[k] + W1[tm[k]];
        const std::int32_t* to = g.toff.data();
        for (int e = 0; e < E; ++e) g.w[e] = pre[to[e + 1]] - pre[to[e]];
        if (static_cast<int>(dist.size()) < g.junctions) dist.resize(g.junctions);
        pattern = g.outPattern;
        for (int p = 0; p < 6; ++p) W[p] = kInf;
        for (int s = 0; s < 3; ++s) {
            if (!(srcMask >> s & 1)) continue;
            bool any = false;
            for (int t = s + 1; t < 4; ++t) any |= g.comp[t] == g.comp[s];
            if (!any) continue;
            Tree& tr = g.tree[s];
            if (!tr.valid || !evalTree(g, s, tr)) dijkstra(g, s, tr, pre[T]);
            for (int t = s + 1; t < 4; ++t)
                if (g.comp[t] == g.comp[s]) W[kPair[s][t]] = dist[g.term[t]] - 1;
        }
    }

    std::int64_t run(int expansions) {
        const int levels = expansions + 1;
        std::vector<std::vector<std::uint8_t>> need(levels + 1, std::vector<std::uint8_t>(R, 0));
        need[levels][in.root] = 1;
        for (int k = levels; k > 0; --k)
            for (int r = 0; r < R; ++r)
                if (need[k][r])
                    for (auto q : distinct[r]) need[k - 1][q] = 1;
        std::vector<std::int64_t> Wa(6 * R, kInf), Wb(6 * R, kInf), W1(6 * R);
        std::vector<std::uint8_t> Pa(R, 0), Pb(R, 0);
        for (int r = 0; r < R; ++r)
            if (need[0][r]) mundane(r, &Wa[6 * r], Pa[r]);
        for (int k = 1; k <= levels; ++k) {
            const int mask = k == levels ? 0b100 : 0b111;  // top level: only Left -> Right
            for (int i = 0; i < 6 * R; ++i) W1[i] = Wa[i] + 1;
            for (int r = 0; r < R; ++r)
                if (need[k][r]) expand(r, W1.data(), Pa.data(), &Wb[6 * r], Pb[r], mask);
            std::swap(Wa, Wb), std::swap(Pa, Pb);
        }
        const std::int64_t d = Wa[6 * in.root + kPair[2][3]];
        return d < kInf ? d : -1;
    }
};

}  // namespace

Input parse(std::string_view text) {
    Input in;
    struct RoomLines {
        char name;
        std::vector<std::string_view> lines;
    };
    std::vector<RoomLines> rooms;
    const char* p = text.data();
    const char* end = p + text.size();
    while (p < end) {
        const char* nl = static_cast<const char*>(std::memchr(p, '\n', static_cast<std::size_t>(end - p)));
        const char* le = nl ? nl : end;
        const char *a = p, *b = le;
        while (a < b && isSpace(*a)) ++a;
        while (b > a && isSpace(b[-1])) --b;
        if (b - a >= 7 && std::memcmp(a, "Room \"", 6) == 0) rooms.push_back({a[6], {}});
        else if (b > a && !rooms.empty()) rooms.back().lines.emplace_back(a, static_cast<std::size_t>(b - a));
        p = le + 1;
    }
    in.rooms = static_cast<int>(rooms.size());
    if (rooms.empty()) return in;
    in.n = static_cast<int>(rooms[0].lines.size() / 2);
    const int n = in.n, nn = n * n;
    std::array<int, 256> index;
    index.fill(-1);
    for (int r = 0; r < in.rooms; ++r) index[static_cast<std::uint8_t>(rooms[r].name)] = r;
    in.root = index['T'];
    in.names.resize(static_cast<std::size_t>(in.rooms) * nn);
    in.open.resize(static_cast<std::size_t>(in.rooms) * nn);
    for (int r = 0; r < in.rooms; ++r) {
        const auto& L = rooms[r].lines;
        if (static_cast<int>(L.size()) != 2 * n) throw std::runtime_error("rooms of different sizes");
        for (int i = 0; i < n; ++i) {
            if (static_cast<int>(L[i].size()) != n || static_cast<int>(L[n + i].size()) != n)
                throw std::runtime_error("non-square room");
            for (int j = 0; j < n; ++j) {
                const int q = index[static_cast<std::uint8_t>(L[i][j])];
                if (q < 0) throw std::runtime_error("unknown room name");
                in.names[static_cast<std::size_t>(r) * nn + i * n + j] = static_cast<std::uint8_t>(q);
                in.open[static_cast<std::size_t>(r) * nn + i * n + j] = L[n + i][j] == '.';
            }
        }
    }
    return in;
}

// The baseline algorithm (Dijkstra over all 4n^2 nodes, BFS from all doors): reference for tests and the fallback
// for inputs with a walled-up doorway (the baseline's BFS starts from such a door cell anyway, which makes the
// matrices asymmetric).
std::int64_t solveReference(const Input& in, int expansions) {
    if (in.root < 0) return -1;
    const int n = in.n, nn = n * n, m = n / 2, R = in.rooms;
    using M = std::array<std::array<std::int64_t, 4>, 4>;
    std::vector<M> dist(R), next(R);
    const int dr[4] = {0, n - 1, m, m}, dc[4] = {m, m, 0, n - 1};
    for (int r = 0; r < R; ++r) {
        const std::uint8_t* o = &in.open[static_cast<std::size_t>(r) * nn];
        for (int a = 0; a < 4; ++a) {
            std::vector<std::int64_t> d(nn, kInf);
            std::queue<int> q;
            d[dr[a] * n + dc[a]] = 0, q.push(dr[a] * n + dc[a]);
            while (!q.empty()) {
                const int v = q.front();
                q.pop();
                for (int k = 0; k < 4; ++k) {
                    const int i = v / n + kDi[k], j = v % n + kDj[k];
                    if (i >= 0 && i < n && j >= 0 && j < n && o[i * n + j] && d[i * n + j] == kInf)
                        d[i * n + j] = d[v] + 1, q.push(i * n + j);
                }
            }
            for (int b = 0; b < 4; ++b) dist[r][a][b] = d[dr[b] * n + dc[b]];
        }
    }
    for (int level = 0; level <= expansions; ++level) {
        for (int r = 0; r < R; ++r) {
            const std::uint8_t* names = &in.names[static_cast<std::size_t>(r) * nn];
            const int entry[4] = {(0 * n + m) * 4 + 0, ((n - 1) * n + m) * 4 + 1, (m * n) * 4 + 2, (m * n + n - 1) * 4 + 3};
            for (int a = 0; a < 4; ++a) {
                std::vector<std::int64_t> best(4 * nn, kInf);
                std::priority_queue<std::pair<std::int64_t, int>, std::vector<std::pair<std::int64_t, int>>,
                                    std::greater<>> pq;
                best[entry[a]] = 0, pq.push({0, entry[a]});
                while (!pq.empty()) {
                    auto [d, v] = pq.top();
                    pq.pop();
                    if (d > best[v]) continue;
                    const int c = v / 4, side = v % 4;
                    const auto& inner = dist[names[c]][side];
                    auto relax = [&](int u, std::int64_t nd) {
                        if (nd < best[u]) best[u] = nd, pq.push({nd, u});
                    };
                    for (int o = 0; o < 4; ++o)
                        if (o != side && inner[o] < kInf) relax(c * 4 + o, d + inner[o]);
                    const int i = c / n + kDi[side], j = c % n + kDj[side];
                    if (i >= 0 && i < n && j >= 0 && j < n) relax((i * n + j) * 4 + kFacing[side], d + 1);
                }
                for (int b = 0; b < 4; ++b) next[r][a][b] = best[entry[b]];
            }
        }
        std::swap(dist, next);
    }
    const std::int64_t d = dist[in.root][2][3];
    return d < kInf ? d : -1;
}

std::int64_t solve(const Input& in, int expansions) {
    if (in.root < 0 || in.n == 0) return -1;
    const int n = in.n, nn = n * n, m = n / 2;
    const int doors[4] = {0 * n + m, (n - 1) * n + m, m * n, m * n + n - 1};
    for (int r = 0; r < in.rooms; ++r)
        for (int d : doors)
            if (!in.open[static_cast<std::size_t>(r) * nn + d]) return solveReference(in, expansions);
    Solver s(in);
    return s.run(expansions);
}

std::int64_t part1(const Input& input) { return solve(input, kExpansions); }

std::int64_t part2(const Input&) { return 0; }  // day 12 has no second puzzle

}  // namespace day12
