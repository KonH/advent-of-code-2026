#include "solution.hpp"

#include <charconv>
#include <algorithm>
#include <numeric>
#include <optional>
#include <ranges>

namespace day11 {

namespace {

/// Reads the next whitespace-separated token and advances `rest` past it.
std::string_view nextToken(std::string_view& rest) {
    auto start = rest.find_first_not_of(' ');
    if (start == std::string_view::npos) {
        rest = {};
        return {};
    }
    rest.remove_prefix(start);
    auto end = rest.find(' ');
    auto tok = rest.substr(0, end);
    rest = end == std::string_view::npos ? std::string_view{} : rest.substr(end + 1);
    return tok;
}

std::int64_t toInt(std::string_view s) {
    std::int64_t v = 0;
    std::from_chars(s.data(), s.data() + s.size(), v);
    return v;
}

Instruction parseLine(std::string_view line) {
    // acc = acc + X [if acc < Y]   or   acc = X - acc [if acc < Y]
    nextToken(line);  // "acc"
    nextToken(line);  // "="
    auto third = nextToken(line);
    Instruction ins;
    if (third == "acc") {
        nextToken(line);  // "+"
        ins.x = toInt(nextToken(line));
    } else {
        ins.reflect = true;
        ins.x = toInt(third);
        nextToken(line);  // "-"
        nextToken(line);  // "acc"
    }
    if (auto kw = nextToken(line); kw == "if") {
        nextToken(line);  // "acc"
        ins.cond = nextToken(line) == "<" ? Cond::Less : Cond::Greater;
        ins.y = toInt(nextToken(line));
    }
    return ins;
}

}  // namespace

Input parse(std::string_view text) {
    Input program;
    for (auto line : text | std::views::split('\n')) {
        std::string_view sv(line.begin(), line.end());
        if (sv.find_first_not_of(" \r\t") == std::string_view::npos) continue;
        program.push_back(parseLine(sv));
    }
    return program;
}

std::int64_t run(const Input& program, std::int64_t acc) {
    for (const auto& ins : program)
        if (ins.applies(acc)) acc = ins.apply(acc);
    return acc;
}

std::int64_t part1(const Input& input) { return run(input, kItem); }

namespace {

/// Maps an interval through the instruction's operation (forward) or its inverse (both are a + X or X - a).
Interval mapThrough(const Instruction& ins, Interval iv, bool inverse) {
    if (ins.reflect) return {ins.x - iv.hi, ins.x - iv.lo};
    auto d = inverse ? -ins.x : ins.x;
    return {iv.lo + d, iv.hi + d};
}

std::optional<Interval> intersect(Interval a, Interval b) {
    Interval r{std::max(a.lo, b.lo), std::min(a.hi, b.hi)};
    if (r.lo <= r.hi) return r;
    return std::nullopt;
}

/// Sorts intervals and merges overlapping or adjacent ones.
void normalize(std::vector<Interval>& v) {
    std::ranges::sort(v);
    std::size_t n = 0;
    for (auto iv : v) {
        if (n > 0 && iv.lo <= v[n - 1].hi + 1)
            v[n - 1].hi = std::max(v[n - 1].hi, iv.hi);
        else
            v[n++] = iv;
    }
    v.resize(n);
}

}  // namespace

std::vector<Interval> preimages(const Input& program, std::int64_t target) {
    std::vector<Interval> set{{target, target}}, next;
    for (const auto& ins : program | std::views::reverse) {
        next.clear();
        Interval taken = ins.cond == Cond::Less ? Interval{kNegInf, ins.y - 1} : Interval{ins.y + 1, kPosInf};
        Interval skipped = ins.cond == Cond::Less ? Interval{ins.y, kPosInf} : Interval{kNegInf, ins.y};
        for (auto iv : set) {
            if (ins.cond == Cond::Always) {
                next.push_back(mapThrough(ins, iv, true));
                continue;
            }
            if (auto t = intersect(mapThrough(ins, iv, true), taken)) next.push_back(*t);
            if (auto s = intersect(iv, skipped)) next.push_back(*s);
        }
        normalize(next);
        set.swap(next);
    }
    return set;
}

std::int64_t part2(const Input& input) {
    auto set = preimages(input, kItem);
    return std::accumulate(set.begin(), set.end(), std::int64_t{0},
                           [](std::int64_t acc, Interval iv) { return acc + iv.hi - iv.lo + 1; });
}

}  // namespace day11
