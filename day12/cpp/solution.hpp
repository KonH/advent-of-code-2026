#pragma once
#include <array>
#include <cstdint>
#include <map>
#include <string>
#include <string_view>
#include <vector>

namespace day12 {

// Door sides, in the order used by every 4x4 distance matrix.
enum Side : int { Top, Bottom, Left, Right };

// One room type: its recursive grid of room names and its mundane wall diagram.
struct Room {
    std::vector<std::string> names;
    std::vector<std::string> walls;
};

using Input = std::map<char, Room>;
using Matrix = std::array<std::array<std::int64_t, 4>, 4>;  // door-to-door distances, kInf = not connected

inline constexpr std::int64_t kInf = INT64_MAX / 4;
inline constexpr char kRoot = 'T';
inline constexpr int kExpansions = 8;

Input parse(std::string_view text);
Matrix mundaneDistances(const std::vector<std::string>& walls);
Matrix expand(const std::vector<std::string>& names, const std::map<char, Matrix>& dist);
std::int64_t solve(const Input& input, int expansions);  // -1 if there is no path
std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day12
