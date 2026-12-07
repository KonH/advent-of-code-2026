#include "solution.hpp"

#include <charconv>
#include <format>
#include <queue>
#include <ranges>
#include <stdexcept>

namespace day07 {

namespace {

std::int64_t toInt(std::string_view s) {
    if (s.starts_with('+')) s.remove_prefix(1);  // from_chars does not accept a leading '+'
    std::int64_t v = 0;
    std::from_chars(s.data(), s.data() + s.size(), v);
    return v;
}

Point toPoint(std::string_view xy) {
    const auto comma = xy.find(',');
    return {toInt(xy.substr(0, comma)), toInt(xy.substr(comma + 1))};
}

}  // namespace

// Lines "X is at 1,2" / "Y is -2,+8 from X" / "Z is between X and Y".
Input parse(std::string_view text) {
    Input in;
    auto id = [&](std::string_view name) {
        return in.ids.try_emplace(std::string(name), static_cast<int>(in.ids.size())).first->second;
    };
    for (auto range : text | std::views::split('\n')) {
        std::string_view line(range.begin(), range.end());
        if (line.ends_with('\r')) line.remove_suffix(1);
        if (line.empty()) continue;
        std::vector<std::string_view> w;
        for (auto word : line | std::views::split(' ')) w.emplace_back(word.begin(), word.end());
        const int target = id(w[0]);
        if (w.size() == 4 && w[2] == "at") {
            const auto p = toPoint(w[3]);
            in.rules.push_back({target, Kind::At, p.x, p.y, -1, -1});
        } else if (w.size() == 5 && w[3] == "from") {
            const auto d = toPoint(w[2]);
            in.rules.push_back({target, Kind::Offset, d.x, d.y, id(w[4]), -1});
        } else if (w.size() == 6 && w[2] == "between") {
            in.rules.push_back({target, Kind::Between, 0, 0, id(w[3]), id(w[5])});
        } else {
            throw std::runtime_error(std::format("unexpected line: {}", line));
        }
    }
    return in;
}

// Worklist in dependency order (like Kahn's topological sort): a rule fires as soon as all of its references are
// known, and the first rule to fire fixes its target. Unknown names and cycles simply never fire.
std::vector<std::optional<Point>> resolve(const Input& in) {
    const auto n = in.ids.size();
    std::vector<std::optional<Point>> pos(n);
    std::vector<int> pending(in.rules.size());       // unresolved dependencies per rule
    std::vector<std::vector<int>> waiting(n);        // rules waiting for each location
    std::queue<int> ready;

    for (auto [r, rule] : std::views::enumerate(in.rules)) {
        auto depend = [&](int loc) { ++pending[r], waiting[loc].push_back(static_cast<int>(r)); };
        if (rule.kind != Kind::At) depend(rule.a);
        if (rule.kind == Kind::Between && rule.b != rule.a) depend(rule.b);
        if (pending[r] == 0) ready.push(static_cast<int>(r));
    }

    while (!ready.empty()) {
        const Rule& rule = in.rules[ready.front()];
        ready.pop();
        if (pos[rule.target]) continue;  // already fixed by another (consistent) rule
        switch (rule.kind) {
            case Kind::At: pos[rule.target] = Point{rule.x, rule.y}; break;
            case Kind::Offset: pos[rule.target] = *pos[rule.a] + Point{rule.x, rule.y}; break;
            case Kind::Between: pos[rule.target] = midpoint(*pos[rule.a], *pos[rule.b]); break;
        }
        for (int next : waiting[rule.target])
            if (--pending[next] == 0) ready.push(next);
    }
    return pos;
}

std::string part1(const Input& in) {
    const auto it = in.ids.find(std::string(kTarget));
    if (it == in.ids.end()) throw std::runtime_error("no SHOVEL");
    const auto p = resolve(in)[it->second];
    if (!p) throw std::runtime_error("SHOVEL cannot be located");
    return std::format("{},{}", p->x, p->y);
}

namespace {

// At: T = (x, y); Offset: T - A = (dx, dy); Between: 2T - A - B = 0.
Equation toEquation(const Rule& r) {
    Equation eq{{}, r.x, r.y};
    auto add = [&](int loc, Fraction v) {
        if (const auto sum = eq.coefficients[loc] + v; sum.isZero()) eq.coefficients.erase(loc);
        else eq.coefficients[loc] = sum;
    };
    switch (r.kind) {
        case Kind::At: add(r.target, 1); break;
        case Kind::Offset: add(r.target, 1), add(r.a, -1); break;
        case Kind::Between: add(r.target, 2), add(r.a, -1), add(r.b, -1); break;
    }
    return eq;
}

// eq -= factor * other
void subtract(Equation& eq, const Equation& other, Fraction factor) {
    for (const auto& [col, v] : other.coefficients) {
        if (const auto sum = eq.coefficients[col] - factor * v; sum.isZero()) eq.coefficients.erase(col);
        else eq.coefficients[col] = sum;
    }
    eq.x = eq.x - factor * other.x;
    eq.y = eq.y - factor * other.y;
}

}  // namespace

// x and y share the coefficients, so every equation carries two right-hand sides. The system is kept fully reduced:
// each new equation is reduced by the existing pivot rows, normalised on its smallest column, and that column is then
// eliminated from all older rows. A row with a single coefficient reads "1 * loc = (x, y)".
std::unordered_map<int, Solved> solveAll(const Input& in) {
    std::unordered_map<int, Equation> pivots;  // pivot column -> reduced row
    for (const auto& rule : in.rules) {
        auto eq = toEquation(rule);
        std::vector<int> cols;
        for (const auto& [col, v] : eq.coefficients)
            if (pivots.contains(col)) cols.push_back(col);
        for (int col : cols)
            if (const auto it = eq.coefficients.find(col); it != eq.coefficients.end()) subtract(eq, pivots.at(col), it->second);
        if (eq.coefficients.empty()) {
            if (!eq.x.isZero() || !eq.y.isZero()) throw std::runtime_error("contradictory instructions");
            continue;  // redundant: already implied by earlier rules
        }
        const auto [pivot, lead] = *eq.coefficients.begin();  // std::map: smallest column first
        for (auto& [col, v] : eq.coefficients) v = v / lead;
        eq.x = eq.x / lead, eq.y = eq.y / lead;
        for (auto& [col, row] : pivots)
            if (const auto it = row.coefficients.find(pivot); it != row.coefficients.end()) subtract(row, eq, it->second);
        pivots.emplace(pivot, std::move(eq));
    }
    std::unordered_map<int, Solved> solved;
    for (const auto& [col, row] : pivots)
        if (row.coefficients.size() == 1) solved.emplace(col, Solved{row.x, row.y});
    return solved;
}

std::string part2(const Input& in) {
    const auto solved = solveAll(in);
    const auto id = in.ids.find(std::string(kPart2Target));
    if (id == in.ids.end() || !solved.contains(id->second)) throw std::runtime_error("X cannot be located");
    const auto [x, y] = solved.at(id->second);
    if (!x.isInteger() || !y.isInteger()) throw std::runtime_error("X is not on integer coordinates");
    return std::format("{},{}", x.num, y.num);
}

}  // namespace day07
