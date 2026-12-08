// Day 7 (optimized set).
//  * parse: the text is copied into a padded buffer and read 8 bytes at a time: a name of <= 8 capital letters is
//    found with a SWAR letter test and *is* its own 64-bit key (longer names, up to 13 letters, are packed
//    base-27 with the top bit set); numbers are converted with SWAR. Open-addressing hash (multiplicative hash,
//    linear probing), rules into flat arrays.
//  * part 1: the baseline's forward worklist (Kahn's algorithm with "any one rule is enough") on flat arrays:
//    pending counters + a CSR waiting list.
//  * part 2: instead of Gauss-Jordan over all 812 equations with exact fractions in hash maps:
//      1. "at" and offset rules only fix *differences*, so a weighted union-find with potentials merges them
//         (value(n) = V(root) + pot(n)); the origin is an extra node with value 0. 460 rules -> 456 components.
//      2. Each "between" rule becomes one equation over component values (2 V_t - V_a - V_b = rhs): 352 rows
//         with <= 3 terms over 455 unknowns.
//      3. Sparse elimination with Markowitz-style pivoting (always a variable with the fewest rows, from a bucket
//         queue of doubly linked lists), fraction-free row updates modulo the Mersenne prime 2^61-1, and every
//         pivot row is dropped once its variable is eliminated (it only defines that variable). X's component is
//         never chosen as a pivot, so X is determined exactly when a row {X: c} is left; its value is rhs / c,
//         read as a symmetric residue (the exact value is an integer coordinate, far below p/2). On the input
//         this is 351 pivots and ~1700 term updates in total; rows never exceed 10 terms.
#include "solution.hpp"

#include <algorithm>
#include <bit>
#include <charconv>
#include <cstring>
#include <memory>
#include <stdexcept>

namespace day07 {

namespace {

constexpr std::uint64_t kGolden = 0x9E3779B97F4A7C15ull;

std::uint64_t pack(std::string_view s) {
    std::uint64_t k = 0;
    for (char c : s) k = k * 27 + static_cast<std::uint64_t>(c - 'A' + 1);
    return k;
}

struct Table {
    std::vector<std::uint64_t>& keys;
    std::vector<std::int32_t>& slots;
    int& names;
    unsigned shift;

    std::size_t mask() const { return keys.size() - 1; }

    void rehash() {
        std::vector<std::uint64_t> oldK = std::move(keys);
        std::vector<std::int32_t> oldS = std::move(slots);
        keys.assign(oldK.size() * 2, 0);
        slots.assign(oldK.size() * 2, -1);
        --shift;
        for (std::size_t i = 0; i < oldK.size(); ++i)
            if (oldK[i]) {
                std::size_t h = (oldK[i] * kGolden) >> shift;
                while (keys[h]) h = (h + 1) & mask();
                keys[h] = oldK[i], slots[h] = oldS[i];
            }
    }

    std::int32_t id(std::uint64_t key) {
        std::size_t h = (key * kGolden) >> shift;
        while (true) {
            const std::uint64_t k = keys[h];
            if (k == key) return slots[h];
            if (k == 0) break;
            h = (h + 1) & mask();
        }
        keys[h] = key;
        slots[h] = names;
        if (static_cast<std::size_t>(++names) * 2 > keys.size()) rehash();
        return names - 1;
    }
};

[[noreturn]] void bad(const char* what) { throw std::runtime_error(what); }

}  // namespace

int Input::find(std::string_view name) const {
    std::uint64_t key = 0;
    if (name.size() <= 8) std::memcpy(&key, name.data(), name.size());
    else key = pack(name) | (1ull << 63);
    unsigned shift = 64 - std::countr_zero(keys.size());
    std::size_t h = (key * kGolden) >> shift;
    while (keys[h]) {
        if (keys[h] == key) return slots[h];
        h = (h + 1) & (keys.size() - 1);
    }
    return -1;
}

namespace {

inline std::uint64_t load8(const char* p) {
    std::uint64_t w;
    std::memcpy(&w, p, 8);
    return w;
}

// Bytes of w that are not 'A'..'Z' have their top bit set in the result.
inline std::uint64_t nonLetters(std::uint64_t w) {
    const std::uint64_t x = w - 0x4141414141414141ull;  // borrows only start at the first non-letter
    return (x | (x + 0x6666666666666666ull)) & 0x8080808080808080ull;  // x > 25 -> 0x80
}

}  // namespace

// "T is at X,Y" / "T is +dx,-dy from A" / "T is between A and B". The text is copied into a buffer with 16 bytes
// of padding so that names and numbers can be read 8 bytes at a time (SWAR): a name of <= 8 letters *is* its key
// (the raw bytes, masked); longer names (up to 13 letters) are packed base-27 with the top bit set.
Input parse(std::string_view text) {
    Input in;
    in.keys.assign(2048, 0);
    in.slots.assign(2048, -1);
    Table table{in.keys, in.slots, in.names, 64 - 11};
    const std::size_t lines = static_cast<std::size_t>(std::count(text.begin(), text.end(), '\n')) + 1;
    for (auto* v : {&in.target, &in.a, &in.b, &in.x, &in.y}) v->resize(lines);
    in.kind.resize(lines);
    std::unique_ptr<char[]> buf(new char[text.size() + 16]);
    std::memcpy(buf.get(), text.data(), text.size());
    std::memset(buf.get() + text.size(), '\n', 16);
    const char* p = buf.get();
    const char* end = p + text.size();
    auto name = [&] {
        const std::uint64_t w = load8(p);
        const std::uint64_t m = nonLetters(w);
        const int len = m ? std::countr_zero(m) >> 3 : 8;
        if (len == 0) bad("bad name");
        if (len < 8 || static_cast<unsigned>(p[8] - 'A') >= 26u) [[likely]] {
            p += len;
            return table.id(w & (~0ull >> (64 - 8 * len)));
        }
        std::uint64_t k = 0;
        const char* s = p;
        while (static_cast<unsigned>(*p - 'A') < 26u) k = k * 27 + static_cast<std::uint64_t>(*p++ - 'A' + 1);
        if (p - s > 13) bad("name too long");
        return table.id(k | (1ull << 63));
    };
    auto integer = [&] {
        const bool neg = *p == '-';
        p += (*p == '-') | (*p == '+');
        const std::uint64_t w = load8(p);
        std::uint64_t x = w - 0x3030303030303030ull;
        const std::uint64_t badBytes = (x | (x + 0x7676767676767676ull)) & 0x8080808080808080ull;
        const int len = std::countr_zero(badBytes) >> 3;  // a non-digit always follows within the padding
        if (len == 0 || len > 7) bad("bad number");
        x <<= 64 - 8 * len;
        x = x * 10 + (x >> 8);
        x = ((x & 0x00FF00FF00FF00FFull) * (1 + (100ull << 16))) >> 16;
        x = ((x & 0x0000FFFF0000FFFFull) * (1 + (10000ull << 32))) >> 32;
        p += len;
        const auto v = static_cast<std::int32_t>(x);
        return neg ? -v : v;
    };
    auto expect = [&](std::string_view lit) {
        if (std::memcmp(p, lit.data(), lit.size()) != 0) bad("syntax");
        p += lit.size();
    };
    std::size_t r = 0;
    while (p < end) {
        if (*p == '\n' || *p == '\r' || *p == ' ') {
            ++p;
            continue;
        }
        const int t = name();
        expect(" is ");
        in.target[r] = t;
        if (*p == 'b') {
            expect("between ");
            in.a[r] = name();
            expect(" and ");
            in.b[r] = name();
            in.kind[r] = Kind::Between, in.x[r] = 0, in.y[r] = 0;
        } else if (*p == 'a') {
            expect("at ");
            in.x[r] = integer();
            expect(",");
            in.y[r] = integer();
            in.kind[r] = Kind::At, in.a[r] = -1, in.b[r] = -1;
        } else {
            in.x[r] = integer();
            expect(",");
            in.y[r] = integer();
            expect(" from ");
            in.a[r] = name();
            in.kind[r] = Kind::Offset, in.b[r] = -1;
        }
        ++r;
    }
    for (auto* v : {&in.target, &in.a, &in.b, &in.x, &in.y}) v->resize(r);
    in.kind.resize(r);
    return in;
}

std::vector<std::optional<Point>> resolve(const Input& in) {
    const int n = in.names;
    const int rules = static_cast<int>(in.kind.size());
    std::vector<std::int32_t> start(n + 2, 0), pending(rules), queue;
    queue.reserve(rules);
    auto inputs = [&](int r, auto&& f) {
        if (in.kind[r] == Kind::Offset) f(in.a[r]);
        else if (in.kind[r] == Kind::Between) {
            f(in.a[r]);
            if (in.b[r] != in.a[r]) f(in.b[r]);
        }
    };
    for (int r = 0; r < rules; ++r) {
        int c = 0;
        inputs(r, [&](int v) { ++start[v + 2], ++c; });
        pending[r] = c;
        if (c == 0) queue.push_back(r);
    }
    for (int v = 0; v < n; ++v) start[v + 2] += start[v + 1];
    std::vector<std::int32_t> waiting(start[n + 1]);
    for (int r = 0; r < rules; ++r) inputs(r, [&](int v) { waiting[start[v + 1]++] = r; });
    // now waiting[start[v] .. start[v+1]) are the rules that need v
    std::vector<std::optional<Point>> pos(n);
    for (std::size_t qi = 0; qi < queue.size(); ++qi) {
        const int r = queue[qi];
        const int t = in.target[r];
        if (pos[t]) continue;
        switch (in.kind[r]) {
            case Kind::At: pos[t] = Point{in.x[r], in.y[r]}; break;
            case Kind::Offset: pos[t] = Point{pos[in.a[r]]->x + in.x[r], pos[in.a[r]]->y + in.y[r]}; break;
            case Kind::Between: {
                const Point pa = *pos[in.a[r]], pb = *pos[in.b[r]];
                pos[t] = Point{(pa.x + pb.x) / 2, (pa.y + pb.y) / 2};
                break;
            }
        }
        for (int i = start[t]; i < start[t + 1]; ++i)
            if (--pending[waiting[i]] == 0) queue.push_back(waiting[i]);
    }
    return pos;
}

std::string format(Point p) {
    char buf[48];
    char* e = std::to_chars(buf, buf + 24, p.x).ptr;
    *e++ = ',';
    e = std::to_chars(e, buf + 48, p.y).ptr;
    return std::string(buf, e);
}

std::string part1(const Input& in) {
    const int id = in.find(kTarget);
    if (id < 0) bad("no SHOVEL");
    const auto pos = resolve(in);
    if (!pos[id]) bad("SHOVEL cannot be placed");
    return format(*pos[id]);
}

namespace {

constexpr std::uint64_t P = (1ull << 61) - 1;

inline std::uint64_t mulmod(std::uint64_t a, std::uint64_t b) {
    __extension__ using u128 = unsigned __int128;
    const u128 x = static_cast<u128>(a) * b;
    std::uint64_t r = (static_cast<std::uint64_t>(x) & P) + static_cast<std::uint64_t>(x >> 61);
    return r >= P ? r - P : r;
}
inline std::uint64_t submod(std::uint64_t a, std::uint64_t b) { return a >= b ? a - b : a + P - b; }
inline std::uint64_t mod(std::int64_t v) {
    const std::int64_t r = v % static_cast<std::int64_t>(P);
    return static_cast<std::uint64_t>(r < 0 ? r + static_cast<std::int64_t>(P) : r);
}
std::uint64_t powmod(std::uint64_t a, std::uint64_t e) {
    std::uint64_t r = 1;
    for (; e; e >>= 1, a = mulmod(a, a))
        if (e & 1) r = mulmod(r, a);
    return r;
}
// The integer whose residue is v; an exact non-integer value would show up as a huge residue.
inline std::int64_t symmetric(std::uint64_t v) {
    const std::int64_t s = v > P / 2 ? -static_cast<std::int64_t>(P - v) : static_cast<std::int64_t>(v);
    if (s > (1ll << 52) || s < -(1ll << 52)) bad("position is not an integer");
    return s;
}

// Row-id list of one variable: inline storage with a heap fallback.
struct Occ {
    static constexpr int kInline = 6;
    std::int32_t inl[kInline];
    std::vector<std::int32_t> heap;
    int size = 0;

    std::int32_t* data() { return size <= kInline && heap.empty() ? inl : heap.data(); }
    void push(std::int32_t r) {
        if (heap.empty() && size < kInline) {
            inl[size++] = r;
            return;
        }
        if (heap.empty()) heap.assign(inl, inl + size);
        heap.push_back(r);
        ++size;
    }
    void remove(std::int32_t r) {
        std::int32_t* d = data();
        for (int i = 0; i < size; ++i)
            if (d[i] == r) {
                d[i] = d[size - 1];
                --size;
                if (!heap.empty()) heap.pop_back();
                return;
            }
    }
};

}  // namespace

std::optional<Point> solve(const Input& in, int id) {
    const int n = in.names;
    const int origin = n;
    const int rules = static_cast<int>(in.kind.size());
    // 1. weighted union-find: value(v) = value(parent) + pot(v) after find, i.e. pot(v) = v - root
    std::vector<std::int32_t> parent(n + 1);
    std::vector<std::int64_t> px(n + 1, 0), py(n + 1, 0);
    for (int v = 0; v <= n; ++v) parent[v] = v;
    std::vector<std::int32_t> path;
    auto find = [&](int v) {
        path.clear();
        while (parent[v] != v) path.push_back(v), v = parent[v];
        // compress: walk the path from the top so every parent's pot is already relative to the root
        for (auto it = path.rbegin(); it != path.rend(); ++it) {
            const int u = *it, pu = parent[u];
            if (pu != v) px[u] += px[pu], py[u] += py[pu];
            parent[u] = v;
        }
        return v;
    };
    for (int r = 0; r < rules; ++r) {
        if (in.kind[r] == Kind::Between) continue;
        const int t = in.target[r], a = in.kind[r] == Kind::At ? origin : in.a[r];
        const int rt = find(t), ra = find(a);
        if (rt == ra) continue;  // implied (the input is consistent)
        // t - a = d  ->  rt = ra + pot(a) + d - pot(t)
        parent[rt] = ra;
        px[rt] = px[a] + in.x[r] - px[t];
        py[rt] = py[a] + in.y[r] - py[t];
    }
    const int ro = find(origin);
    const std::int64_t vox = -px[origin], voy = -py[origin];  // value of the origin's root
    const int rx = find(id);
    if (rx == ro) return Point{vox + px[id], voy + py[id]};

    // 2. between rules -> rows over component variables (the origin's component is known). Rows are fixed-capacity
    //    slices of two flat arrays (var ids, coefficients mod p), allocated uninitialised.
    constexpr int kCap = 24;
    int betweens = 0;
    for (int r = 0; r < rules; ++r) betweens += in.kind[r] == Kind::Between;
    std::vector<std::int32_t> varOf(n + 1, -1);
    int vars = 0;
    std::unique_ptr<std::int32_t[]> tv(new std::int32_t[static_cast<std::size_t>(betweens) * kCap]);
    std::unique_ptr<std::uint64_t[]> tc(new std::uint64_t[static_cast<std::size_t>(betweens) * kCap]);
    std::vector<std::uint8_t> len(betweens);
    std::vector<std::uint64_t> rhsX(betweens), rhsY(betweens);
    int rows = 0;
    for (int r = 0; r < rules; ++r) {
        if (in.kind[r] != Kind::Between) continue;
        const int nodes[3] = {in.target[r], in.a[r], in.b[r]};
        constexpr std::int64_t coefs[3] = {2, -1, -1};
        int rv[3], cnt = 0;
        std::int64_t c[3];
        std::int64_t bx = 0, by = 0;
        for (int k = 0; k < 3; ++k) {
            const int v = nodes[k];
            const int root = find(v);
            bx -= coefs[k] * px[v], by -= coefs[k] * py[v];
            if (root == ro) {
                bx -= coefs[k] * vox, by -= coefs[k] * voy;
                continue;
            }
            if (varOf[root] < 0) varOf[root] = vars++;
            const int var = varOf[root];
            int j = 0;
            while (j < cnt && rv[j] != var) ++j;
            if (j == cnt) rv[cnt] = var, c[cnt++] = 0;
            c[j] += coefs[k];
        }
        const std::size_t base = static_cast<std::size_t>(rows) * kCap;
        int l = 0;
        for (int j = 0; j < cnt; ++j)
            if (c[j] != 0) tv[base + l] = rv[j], tc[base + l] = mod(c[j]), ++l;
        len[rows] = static_cast<std::uint8_t>(l);
        rhsX[rows] = mod(bx), rhsY[rows] = mod(by);
        ++rows;
    }
    if (varOf[rx] < 0) return std::nullopt;  // X's component is not tied to anything known
    const int xv = varOf[rx];

    // 3. sparse elimination, Markowitz pivoting (bucket queue keyed by row count), fraction-free mod p
    std::vector<Occ> occ(vars);
    for (int r = 0; r < rows; ++r)
        for (int j = 0; j < len[r]; ++j) occ[tv[static_cast<std::size_t>(r) * kCap + j]].push(r);
    // buckets: doubly linked lists of live non-X variables per row count
    const int maxCount = rows + 1;
    std::vector<std::int32_t> head(maxCount + 1, -1), next(vars, -1), prev(vars, -1), bucketOf(vars, -1);
    auto unlink = [&](int v) {
        const int b = bucketOf[v];
        if (b < 0) return;
        if (prev[v] >= 0) next[prev[v]] = next[v];
        else head[b] = next[v];
        if (next[v] >= 0) prev[next[v]] = prev[v];
        bucketOf[v] = -1;
    };
    int minBucket = maxCount;
    auto link = [&](int v) {
        const int b = occ[v].size;
        prev[v] = -1, next[v] = head[b];
        if (head[b] >= 0) prev[head[b]] = v;
        head[b] = v, bucketOf[v] = b;
        if (b < minBucket) minBucket = b;
    };
    std::vector<std::uint8_t> dead(vars, 0);
    auto touch = [&](int v) {  // v's row count changed
        if (v == xv || dead[v]) return;
        unlink(v);
        link(v);
    };
    for (int v = 0; v < vars; ++v)
        if (v != xv) link(v);
    while (true) {
        while (minBucket <= maxCount && head[minBucket] < 0) ++minBucket;
        if (minBucket > maxCount) break;
        const int v = head[minBucket];
        unlink(v);
        dead[v] = 1;
        const int c = occ[v].size;
        if (c == 0) continue;
        // pivot row: the shortest row containing v
        std::int32_t* rs = occ[v].data();
        int r = rs[0];
        for (int i = 1; i < c; ++i)
            if (len[rs[i]] < len[r]) r = rs[i];
        const std::size_t rb = static_cast<std::size_t>(r) * kCap;
        const int lr = len[r];
        std::uint64_t a = 0;
        for (int j = 0; j < lr; ++j)
            if (tv[rb + j] == v) a = tc[rb + j];
        // copy the other rows' ids first: occ[v] changes while we eliminate
        std::int32_t others[64];
        std::vector<std::int32_t> big;
        std::int32_t* list = others;
        int m = 0;
        if (c > 64) big.resize(c), list = big.data();
        for (int i = 0; i < c; ++i)
            if (rs[i] != r) list[m++] = rs[i];
        for (int oi = 0; oi < m; ++oi) {
            const int i = list[oi];
            const std::size_t eb = static_cast<std::size_t>(i) * kCap;
            std::int32_t* EV = &tv[eb];
            std::uint64_t* EC = &tc[eb];
            int le = len[i];
            std::uint64_t bcoef = 0;
            for (int j = 0; j < le; ++j)
                if (EV[j] == v) bcoef = EC[j];
            // E <- a*E - b*R
            for (int j = 0; j < le; ++j) EC[j] = mulmod(EC[j], a);
            for (int k = 0; k < lr; ++k) {
                const int var = tv[rb + k];
                const std::uint64_t d = mulmod(bcoef, tc[rb + k]);
                int j = 0;
                while (j < le && EV[j] != var) ++j;
                if (j == le) {
                    if (d != 0) {
                        if (le == kCap) bad("row too long");
                        EV[le] = var, EC[le] = P - d, ++le;
                        occ[var].push(i);
                        touch(var);
                    }
                } else if ((EC[j] = submod(EC[j], d)) == 0) {
                    --le;
                    EV[j] = EV[le], EC[j] = EC[le];
                    occ[var].remove(i);
                    touch(var);
                }
            }
            len[i] = static_cast<std::uint8_t>(le);
            rhsX[i] = submod(mulmod(rhsX[i], a), mulmod(bcoef, rhsX[r]));
            rhsY[i] = submod(mulmod(rhsY[i], a), mulmod(bcoef, rhsY[r]));
        }
        // drop the pivot row: it only defines v
        for (int j = 0; j < lr; ++j) {
            occ[tv[rb + j]].remove(r);
            touch(tv[rb + j]);
        }
        len[r] = 0;
    }
    for (int r = 0; r < rows; ++r)
        if (len[r] == 1 && tv[static_cast<std::size_t>(r) * kCap] == xv) {
            const std::uint64_t inv = powmod(tc[static_cast<std::size_t>(r) * kCap], P - 2);
            return Point{symmetric(mulmod(rhsX[r], inv)) + px[id], symmetric(mulmod(rhsY[r], inv)) + py[id]};
        }
    return std::nullopt;
}

std::string part2(const Input& in) {
    const int id = in.find(kPart2Target);
    if (id < 0) bad("no X");
    const auto p = solve(in, id);
    if (!p) bad("X is not determined");
    return format(*p);
}

}  // namespace day07
