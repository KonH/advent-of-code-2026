// Day 11 (optimized set): Sprawling Warehouse.
//
// Part 2 walks the program backwards from the output interval [2026, 2026], keeping the set of values as a list of
// closed intervals that is always sorted, disjoint and non-adjacent. With that invariant every backward step is
// linear in the number of intervals:
//   * unconditional add:      every interval is shifted by -X                  (order preserved)
//   * unconditional reflect:  every interval becomes [X - hi, X - lo], reversed (order reversed)
//   * conditional:            the preimages from the "taken" region and the originals from the "skipped" region
//                             are two individually ordered streams that lie on opposite sides of Y, so they are
//                             written one after the other; only the single junction between them can be adjacent
//                             and is merged there. The needed range of the source is found by binary search, and
//                             for a reflection only that range is transformed.
// Consecutive unconditional instructions are fused into one backward map during parsing, and the two scratch
// buffers are kept (capacity only) between calls so that they are not re-allocated and zero-filled every time.
#include "solution.hpp"

#include <algorithm>
#include <cstring>
#include <span>

namespace day11 {

namespace {

using i64 = std::int64_t;
constexpr i64 kNegInf = -(i64(1) << 62);
constexpr i64 kPosInf = i64(1) << 62;

// ---------------------------------------------------------------------------------------------------------
// Parsing

struct Scanner {
    const char* p;
    const char* e;
    void skip() {
        while (p < e && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r' || *p == '\f' || *p == '\v')) ++p;
    }
    bool literal(char c) {
        skip();
        if (p < e && *p == c) { ++p; return true; }
        return false;
    }
    bool word(std::string_view w) {
        skip();
        if (static_cast<size_t>(e - p) >= w.size() && std::memcmp(p, w.data(), w.size()) == 0) {
            p += w.size();
            return true;
        }
        return false;
    }
    bool integer(i64& out) {
        skip();
        bool neg = false;
        if (p < e && (*p == '-' || *p == '+')) { neg = *p == '-'; ++p; }
        if (p >= e || *p < '0' || *p > '9') return false;
        std::uint64_t v = 0;
        while (p < e && *p >= '0' && *p <= '9') { v = v * 10 + static_cast<unsigned>(*p - '0'); ++p; }
        out = neg ? -static_cast<i64>(v) : static_cast<i64>(v);
        return true;
    }
};

// Grammar per instruction: "acc" "=" ( "acc" "+" X | X "-" "acc" ) [ "if" "acc" ("<" | ">") Y ]
bool parseProgram(std::string_view text, std::vector<Instruction>& out) {
    Scanner s{text.data(), text.data() + text.size()};
    for (;;) {
        s.skip();
        if (s.p >= s.e) return true;
        Instruction in;
        if (!s.word("acc") || !s.literal('=')) return false;
        s.skip();
        if (s.p >= s.e) return false;
        if (*s.p == 'a') {
            if (!s.word("acc") || !s.literal('+') || !s.integer(in.x)) return false;
            in.reflect = 0;
        } else {
            if (!s.integer(in.x) || !s.literal('-') || !s.word("acc")) return false;
            in.reflect = 1;
        }
        s.skip();
        if (s.p < s.e && *s.p == 'i') {
            if (!s.word("if") || !s.word("acc")) return false;
            s.skip();
            if (s.p >= s.e || (*s.p != '<' && *s.p != '>')) return false;
            in.cond = *s.p == '<' ? 1 : 2;
            ++s.p;
            if (!s.integer(in.y)) return false;
        }
        out.push_back(in);
    }
}

// Composes the backward maps of consecutive unconditional instructions (last instruction first).
void buildBackward(const std::vector<Instruction>& prog, std::vector<Step>& steps) {
    steps.clear();
    int i = static_cast<int>(prog.size()) - 1;
    while (i >= 0) {
        const Instruction& in = prog[i];
        if (in.cond != 0) {
            steps.push_back(Step{in.x, in.y, in.reflect, in.cond});
            --i;
            continue;
        }
        // current composed map: v -> v + a (reflect = 0) or v -> c - v (reflect = 1)
        bool refl = in.reflect;
        i64 a = -in.x, c = in.x;
        --i;
        while (i >= 0 && prog[i].cond == 0) {
            const Instruction& nx = prog[i];
            if (!nx.reflect) {
                if (!refl) a -= nx.x; else c -= nx.x;
            } else if (!refl) {
                refl = true;
                c = nx.x - a;
            } else {
                refl = false;
                a = nx.x - c;
            }
            --i;
        }
        steps.push_back(Step{refl ? c : a, 0, static_cast<std::uint8_t>(refl), 0});
    }
}

// ---------------------------------------------------------------------------------------------------------
// Backward interval propagation

struct Scratch {
    std::vector<Interval> a, b;
};
thread_local Scratch scratch;

inline i64 maxI(i64 x, i64 y) { return x > y ? x : y; }

// first index with hi >= v
inline int firstHiGe(const Interval* s, int k, i64 v) {
    int lo = 0, hi = k;
    while (lo < hi) {
        int m = (lo + hi) >> 1;
        if (s[m].hi < v) lo = m + 1; else hi = m;
    }
    return lo;
}

// first index with lo > v (number of intervals with lo <= v)
inline int firstLoGt(const Interval* s, int k, i64 v) {
    int lo = 0, hi = k;
    while (lo < hi) {
        int m = (lo + hi) >> 1;
        if (s[m].lo <= v) lo = m + 1; else hi = m;
    }
    return lo;
}

// Writes the backward image of s[0, k) under a conditional instruction; returns {count, left stream length}.
inline std::pair<int, int> conditionalStep(const Interval* __restrict s, int k, Interval* __restrict d,
                                           const Step& st) {
    const i64 x = st.a, y = st.b;
    int n = 0, left = 0;
    if (st.cond == 1) {
        // left = taken region (-inf, y-1]: preimages; right = skipped region [y, +inf): originals
        const i64 thi = y - 1;
        if (!st.reflect) {
            // mapped = s - x (ascending); prefix with mapped.lo <= thi  <=>  lo <= thi + x
            int j = firstLoGt(s, k, thi + x);
            for (int q = 0; q < j; ++q) d[n++] = {s[q].lo - x, s[q].hi - x};
            if (j > 0 && d[n - 1].hi > thi) d[n - 1].hi = thi;
        } else {
            // mapped ascending = reversed s, mapped = (x - hi, x - lo); suffix with hi >= x - thi
            int a = firstHiGe(s, k, x - thi);
            for (int q = k - 1; q >= a; --q) d[n++] = {x - s[q].hi, x - s[q].lo};
            if (k > a && d[n - 1].hi > thi) d[n - 1].hi = thi;
        }
        left = n;
        int i = firstHiGe(s, k, y);
        if (i < k) {
            std::memcpy(d + n, s + i, sizeof(Interval) * static_cast<size_t>(k - i));
            if (d[n].lo < y) d[n].lo = y;
            n += k - i;
        }
    } else {
        // left = skipped region (-inf, y]: originals; right = taken region [y+1, +inf): preimages
        int j = firstLoGt(s, k, y);
        if (j > 0) {
            std::memcpy(d, s, sizeof(Interval) * static_cast<size_t>(j));
            n = j;
            if (d[n - 1].hi > y) d[n - 1].hi = y;
        }
        left = n;
        const i64 tlo = y + 1;
        if (!st.reflect) {
            // suffix with mapped.hi >= tlo  <=>  hi >= tlo + x
            int i = firstHiGe(s, k, tlo + x);
            int st0 = n;
            for (int q = i; q < k; ++q) d[n++] = {s[q].lo - x, s[q].hi - x};
            if (n > st0 && d[st0].lo < tlo) d[st0].lo = tlo;
        } else {
            // prefix with lo <= x - tlo, reversed
            int b = firstLoGt(s, k, x - tlo);
            int st0 = n;
            for (int q = b - 1; q >= 0; --q) d[n++] = {x - s[q].hi, x - s[q].lo};
            if (n > st0 && d[st0].lo < tlo) d[st0].lo = tlo;
        }
    }
    return {n, left};
}

// Runs the backward propagation; returns the final intervals as a view into the scratch buffer.
std::span<const Interval> propagateView(const Input& in, i64 target) {
    Scratch& sc = scratch;
    if (sc.a.size() < (1u << 18)) {
        sc.a.resize(1u << 18);
        sc.b.resize(1u << 18);
    }
    sc.a[0] = {target, target};
    int k = 1;
    for (const Step& st : in.backward) {
        if (sc.b.size() < 2 * static_cast<size_t>(k) + 4) {
            size_t need = 3 * static_cast<size_t>(k) + 6;
            sc.a.resize(need);
            sc.b.resize(need);
        }
        const Interval* s = sc.a.data();
        Interval* d = sc.b.data();
        if (st.cond == 0) {
            if (!st.reflect) {
                const i64 a = st.a;
                if (a != 0) {
                    for (int i = 0; i < k; ++i) d[i] = {s[i].lo + a, s[i].hi + a};
                    std::swap(sc.a, sc.b);
                }
            } else {
                const i64 c = st.a;
                for (int i = 0; i < k; ++i) d[i] = {c - s[k - 1 - i].hi, c - s[k - 1 - i].lo};
                std::swap(sc.a, sc.b);
            }
            continue;
        }
        auto [n, left] = conditionalStep(s, k, d, st);
        if (left > 0 && left < n && d[left].lo <= d[left - 1].hi + 1) {
            d[left - 1].hi = maxI(d[left - 1].hi, d[left].hi);
            std::memmove(d + left, d + left + 1, sizeof(Interval) * static_cast<size_t>(n - left - 1));
            --n;
        }
        k = n;
        std::swap(sc.a, sc.b);
    }
    return std::span<const Interval>(sc.a.data(), static_cast<size_t>(k));
}

std::vector<Interval> propagate(const Input& in, i64 target) {
    auto v = propagateView(in, target);
    return std::vector<Interval>(v.begin(), v.end());
}

// General fallback (the baseline algorithm): works on any list of intervals, sorting and merging after each step.
std::vector<Interval> propagateGeneric(const std::vector<Instruction>& prog, i64 target) {
    std::vector<Interval> set{{target, target}}, next;
    for (auto it = prog.rbegin(); it != prog.rend(); ++it) {
        const Instruction& in = *it;
        next.clear();
        auto inv = [&](Interval iv) { return in.reflect ? Interval{in.x - iv.hi, in.x - iv.lo}
                                                        : Interval{iv.lo - in.x, iv.hi - in.x}; };
        for (Interval iv : set) {
            if (in.cond == 0) {
                next.push_back(inv(iv));
                continue;
            }
            Interval taken = in.cond == 1 ? Interval{kNegInf, in.y - 1} : Interval{in.y + 1, kPosInf};
            Interval skipped = in.cond == 1 ? Interval{in.y, kPosInf} : Interval{kNegInf, in.y};
            Interval m = inv(iv);
            i64 lo = std::max(m.lo, taken.lo), hi = std::min(m.hi, taken.hi);
            if (lo <= hi) next.push_back({lo, hi});
            lo = std::max(iv.lo, skipped.lo), hi = std::min(iv.hi, skipped.hi);
            if (lo <= hi) next.push_back({lo, hi});
        }
        std::sort(next.begin(), next.end(), [](Interval p, Interval q) { return p.lo < q.lo || (p.lo == q.lo && p.hi < q.hi); });
        set.clear();
        for (Interval iv : next) {
            if (!set.empty() && iv.lo <= set.back().hi + 1) set.back().hi = std::max(set.back().hi, iv.hi);
            else set.push_back(iv);
        }
    }
    return set;
}

}  // namespace

Input parse(std::string_view text) {
    Input in;
    in.ok = parseProgram(text, in.program);
    if (in.ok) buildBackward(in.program, in.backward);
    return in;
}

std::int64_t run(const Input& input, std::int64_t acc) {
    for (const Instruction& in : input.program) {
        bool applies = in.cond == 0 || (in.cond == 1 ? acc < in.y : acc > in.y);
        if (applies) acc = in.reflect ? in.x - acc : acc + in.x;
    }
    return acc;
}

std::vector<Interval> preimages(const Input& input, std::int64_t target) {
    if (!input.ok) return propagateGeneric(input.program, target);
    return propagate(input, target);
}

std::int64_t part1(const Input& input) { return run(input, kItem); }

std::int64_t part2(const Input& input) {
    i64 sum = 0;
    if (!input.ok) {
        for (Interval iv : propagateGeneric(input.program, kItem)) sum += iv.hi - iv.lo + 1;
        return sum;
    }
    for (Interval iv : propagateView(input, kItem)) sum += iv.hi - iv.lo + 1;
    return sum;
}

}  // namespace day11
