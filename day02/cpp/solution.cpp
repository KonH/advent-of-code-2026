#include "solution.hpp"

#include <array>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace day02 {

namespace {

constexpr int kColours = static_cast<int>(palette.size());

// Lookup table letter -> colour index (-1 for anything else), built at compile time.
constexpr auto kIndex = [] {
    std::array<std::int8_t, 256> t{};
    t.fill(-1);
    for (std::size_t i = 0; i < palette.size(); ++i) t[static_cast<unsigned char>(palette[i])] = static_cast<std::int8_t>(i);
    return t;
}();

// Distance to the next waypoint of colour `to` (a full lap when equal).
constexpr int step(int from, int to) {
    const int d = (to - from + kColours) % kColours;
    return d == 0 ? kColours : d;
}
static_assert(step(0, 1) == 1 && step(4, 4) == 6 && step(5, 4) == 5);

}  // namespace

Input parse(std::string_view text) {
    Input program;
    program.reserve(text.size());
    for (unsigned char c : text) {
        if (c == '\n' || c == '\r' || c == ' ') continue;
        const auto i = kIndex[c];
        if (i < 0) throw std::invalid_argument(std::string("unknown colour ") + static_cast<char>(c));
        program.push_back(static_cast<std::uint8_t>(i));
    }
    return program;
}

std::int64_t part1(const Input& program) {
    std::int64_t total = 0;
    int pos = 0;
    for (int c : program) {
        total += step(pos, c);
        pos = c;
    }
    return total;
}

// Greedy reordering: standing on colour p the best instruction is p itself (a full lap), so all remaining
// p's are consumed at once; then the next best is p-1 (distance 5), p-2 (4), ... Only counts matter.
std::int64_t part2(const Input& program) {
    std::array<std::int64_t, kColours> counts{};
    for (int c : program) ++counts[c];

    std::int64_t total = 0;
    int pos = 0;
    for (;;) {
        total += kColours * std::exchange(counts[pos], 0);
        std::optional<int> next;
        for (int k = 1; k < kColours && !next; ++k)
            if (const int c = (pos - k + kColours) % kColours; counts[c] > 0) next = c;
        if (!next) return total;
        total += step(pos, *next);
        --counts[*next];
        pos = *next;
    }
}

}  // namespace day02
