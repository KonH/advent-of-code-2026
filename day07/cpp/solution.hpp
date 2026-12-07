#pragma once
#include <cstdint>
#include <map>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace day07 {

// How a location is described: absolute coordinates, an offset from another location, or the midpoint of two others.
enum class Kind : std::uint8_t { At, Offset, Between };

// One instruction line "target is …". a/b are the referenced location ids (-1 when unused), x/y the absolute
// coordinates (At) or the offset (Offset).
struct Rule {
    int target;
    Kind kind;
    std::int64_t x, y;
    int a, b;
};

struct Point {
    std::int64_t x, y;
    friend constexpr Point operator+(Point p, Point q) { return {p.x + q.x, p.y + q.y}; }
    friend constexpr bool operator==(Point, Point) = default;
};

constexpr Point midpoint(Point p, Point q) { return {(p.x + q.x) / 2, (p.y + q.y) / 2}; }

// Every location name mapped to a dense id (first-seen order) plus all instruction lines. A location may be described
// by several rules, some of them unusable because they reference names that are never defined.
struct Input {
    std::unordered_map<std::string, int> ids;
    std::vector<Rule> rules;
};

inline constexpr std::string_view kTarget = "SHOVEL";
inline constexpr std::string_view kPart2Target = "X";

// An exact rational number num/den (den > 0, lowest terms). The values in this puzzle stay tiny (< 2^23).
struct Fraction {
    std::int64_t num = 0, den = 1;
    constexpr Fraction(std::int64_t n = 0, std::int64_t d = 1) {
        if (d < 0) n = -n, d = -d;
        const auto g = std::gcd(n, d);
        num = g > 1 ? n / g : n, den = g > 1 ? d / g : d;
    }
    constexpr bool isZero() const { return num == 0; }
    constexpr bool isInteger() const { return den == 1; }
    friend constexpr Fraction operator-(Fraction a) { return {-a.num, a.den}; }
    friend constexpr Fraction operator+(Fraction a, Fraction b) { return {a.num * b.den + b.num * a.den, a.den * b.den}; }
    friend constexpr Fraction operator-(Fraction a, Fraction b) { return a + -b; }
    friend constexpr Fraction operator*(Fraction a, Fraction b) { return {a.num * b.num, a.den * b.den}; }
    friend constexpr Fraction operator/(Fraction a, Fraction b) { return {a.num * b.den, a.den * b.num}; }
    friend constexpr bool operator==(Fraction, Fraction) = default;
};

// One linear equation  sum(coef * pos[loc]) = (x, y), stored sparsely (at most a handful of terms).
struct Equation {
    std::map<int, Fraction> coefficients;
    Fraction x, y;
};

struct Solved {
    Fraction x, y;
};

Input parse(std::string_view text);
// Every derivable location (dependency order); locations that cannot be derived stay empty.
std::vector<std::optional<Point>> resolve(const Input& input);
std::string part1(const Input& input);
// Treats every rule as a linear equation and solves the whole system (Gauss-Jordan, exact fractions); returns the
// locations whose coordinates are uniquely determined.
std::unordered_map<int, Solved> solveAll(const Input& input);
std::string part2(const Input& input);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day07
