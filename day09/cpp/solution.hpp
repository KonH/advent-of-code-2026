#pragma once
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace day09 {

/// Grid with a one-tile border of obstructions, stored flat (row-major, stride = width + 2).
/// `known` holds the port mask of tiles given in the input (bit 0 = N, 1 = E, 2 = S, 3 = W), 0 for '.'.
struct Board {
    int height = 0;
    int width = 0;
    int stride = 0;
    std::vector<std::uint8_t> obst;
    std::vector<std::uint8_t> known;
};

using Input = Board;

Board parse(std::string_view text);

/// Propagate the edge states; returns (yes, no) masks per padded cell.
std::pair<std::vector<std::uint8_t>, std::vector<std::uint8_t>> deduce(const Board& board);

std::int64_t part1(const Input& input);
std::int64_t part2(const Input& input);

// Puzzle examples (tests.cpp); returns a process exit code.
int runSelfTest();

}  // namespace day09
