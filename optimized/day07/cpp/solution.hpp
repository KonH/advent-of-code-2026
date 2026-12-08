#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace day07 {

enum class Kind : std::uint8_t { At, Offset, Between };

// Rules in structure-of-arrays form; names are dense ids (first-seen order). Names (A-Z, at most 13 letters) are
// packed base-27 into a 64-bit key and found with an open-addressing hash table.
struct Input {
    std::vector<std::uint64_t> keys;  // hash table: packed name (0 = empty)
    std::vector<std::int32_t> slots;  // hash table: id
    int names = 0;
    std::vector<Kind> kind;
    std::vector<std::int32_t> target, a, b;  // a/b = -1 when unused
    std::vector<std::int32_t> x, y;          // At: coordinates, Offset: offset

    int find(std::string_view name) const;  // -1 if the name never occurs
};

struct Point {
    std::int64_t x, y;
    friend constexpr bool operator==(Point, Point) = default;
};

inline constexpr std::string_view kTarget = "SHOVEL";
inline constexpr std::string_view kPart2Target = "X";

Input parse(std::string_view text);
std::vector<std::optional<Point>> resolve(const Input& in);   // part 1 machinery: forward worklist
std::optional<Point> solve(const Input& in, int id);          // part 2 machinery: the whole system
std::string part1(const Input& in);
std::string part2(const Input& in);

int runSelfTest();

}  // namespace day07
