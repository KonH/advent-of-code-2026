// Puzzle examples plus randomized grids (shuffled ids, random orientation), runnable via --self-test.
#include <algorithm>
#include <array>
#include <cstdint>
#include <print>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include "solution.hpp"

namespace day06 {

namespace {
constexpr std::string_view example = "7-8\n6-9,8\n1-4,6\n5-7,6,2\n9-2,4\n3-1\n8-3\n";
}

int runSelfTest() {
    int failures = 0;
    auto check = [&](std::string_view name, std::int64_t got, std::int64_t want) {
        if (got != want) {
            std::println("FAIL {}: got {}, want {}", name, got, want);
            ++failures;
        }
    };
    auto checkPoint = [&](std::string_view name, Point got, Point want) {
        if (got != want) {
            std::println("FAIL {}: got {},{}, want {},{}", name, got.x, got.y, want.x, want.y);
            ++failures;
        }
    };
    const auto input = parse(example);
    check("example lights", input.lights, 9);
    check("part1 example", part1(input), 6);
    constexpr std::array<Anchor, 3> exampleAnchors{{{1, 11, 20}, {2, 10, 22}, {3, 12, 20}}};
    checkPoint("part2 example", place(input, exampleAnchors, 7), {12, 22});
    constexpr std::array<Anchor, 3> spaced{{{1, 22, 40}, {2, 20, 44}, {3, 24, 40}}};
    checkPoint("part2 example, spacing 2", place(input, spaced, 7), {24, 44});
    check("duplicate wires ignored", parse("1-2\n2-1\n3-1,4\n4-2\n").lights, 4);

    // random odd grids: ids shuffled, wires listed once or twice in random order, random symmetry and spacing
    std::mt19937 rng(6);
    for (int trial = 0; trial < 200; ++trial) {
        const int n = 3 + 2 * static_cast<int>(rng() % 12);
        std::vector<int> ids(3000);
        for (int i = 0; i < 3000; ++i) ids[i] = i + 1;
        std::shuffle(ids.begin(), ids.end(), rng);
        ids.resize(n * n);
        auto at = [&](int r, int c) { return ids[r * n + c]; };
        std::string text;
        std::vector<int> order(n * n);
        for (int i = 0; i < n * n; ++i) order[i] = i;
        std::shuffle(order.begin(), order.end(), rng);
        // every wire is listed at one random endpoint, ~10% of them at both
        std::vector<std::vector<int>> wires(n * n);
        auto wire = [&](int i, int j) {
            if (rng() & 1) std::swap(i, j);
            wires[i].push_back(j);
            if (rng() % 10 == 0) wires[j].push_back(i);
        };
        for (int r = 0; r < n; ++r)
            for (int c = 0; c < n; ++c) {
                if (c + 1 < n) wire(r * n + c, r * n + c + 1);
                if (r + 1 < n) wire(r * n + c, (r + 1) * n + c);
            }
        for (int i : order) {
            if (wires[i].empty()) continue;
            text += std::to_string(ids[i]) + "-";
            for (std::size_t k = 0; k < wires[i].size(); ++k) text += (k ? "," : "") + std::to_string(ids[wires[i][k]]);
            text += "\n";
        }
        const auto g = parse(text);
        check("random lights", g.lights, n * n);
        check("random centre", part1(g), at(n / 2, n / 2));
        // anchors: cells (0,0),(0,1),(1,0) placed with a random symmetry and spacing
        const int sw = rng() & 1, sx = rng() & 1 ? 1 : -1, sy = rng() & 1 ? 1 : -1, sp = 1 + rng() % 5;
        auto plane = [&](int r, int c) {
            const std::int64_t a = sw ? c : r, b = sw ? r : c;
            return Point{100 + sp * sx * a, 200 + sp * sy * b};
        };
        const int r0 = rng() % n, c0 = rng() % n, r1 = rng() % n, c1 = rng() % n, r2 = rng() % n, c2 = rng() % n;
        if ((r0 == r1 && c0 == c1) || (r0 - r1) * (c0 - c2) == (r0 - r2) * (c0 - c1)) continue;  // need 3 non-collinear
        const Point p0 = plane(r0, c0), p1 = plane(r1, c1), p2 = plane(r2, c2);
        const std::array<Anchor, 3> an{{{at(r0, c0), p0.x, p0.y}, {at(r1, c1), p1.x, p1.y}, {at(r2, c2), p2.x, p2.y}}};
        const int rt = rng() % n, ct = rng() % n;
        checkPoint("random placement", place(g, an, at(rt, ct)), plane(rt, ct));
    }
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day06
