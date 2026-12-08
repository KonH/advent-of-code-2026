// Puzzle examples plus randomized consistency checks, runnable via --self-test.
#include <format>
#include <optional>
#include <print>
#include <random>
#include <string>
#include <string_view>
#include <vector>

#include "solution.hpp"

namespace day07 {

namespace {

constexpr std::string_view example =
    "A is at 10606,13707\n"
    "B is +17,-161 from A\n"
    "C is -91,+60 from D\n"
    "E is at 10379,13888\n"
    "G is +0,-0 from H\n"
    "SHOVEL is between F and C\n"
    "F is at 9960,13817\n"
    "D is between E and B\n";

constexpr std::string_view backwards =
    "M is between P and Q\n"
    "P is +2,+0 from Q\n"
    "M is at 5,5\n"
    "X is -1,+3 from Q\n"
    "Z is between X and UNKNOWN\n";


}  // namespace

int runSelfTest() {
    int failures = 0;
    auto check = [&](const std::string& name, bool ok) {
        if (!ok) {
            std::println("FAIL {}", name);
            ++failures;
        }
    };
    const auto in = parse(example);
    const auto pos = resolve(in);
    auto at = [&](const char* name) { return pos[in.find(name)]; };
    check("example B", at("B") == Point{10623, 13546});
    check("example D", at("D") == Point{10501, 13717});
    check("example C", at("C") == Point{10410, 13777});
    check("example G (unknown H)", !at("G").has_value());
    check("part1 example", part1(in) == "10185,13797");
    for (const char* nm : {"A", "B", "C", "D", "E", "F", "G", "H", "SHOVEL"})
        check(std::string("solver agrees with resolver: ") + nm, solve(in, in.find(nm)) == at(nm));
    const auto back = parse(backwards);
    check("forward resolver cannot place X", !resolve(back)[back.find("X")].has_value());
    check("part2 backwards example", part2(back) == "3,8");
    check("Z stays unknown", !solve(back, back.find("Z")).has_value());
    check("unknown name", back.find("NOPE") == -1);
    const auto longNames = parse("ABCDEFGHIJKLM is at 1,2\nABCDEFGHI is +2,+2 from ABCDEFGHIJKLM\nX is between ABCDEFGHI and ABCDEFGHIJKLM\n");
    check("long names part2", part2(longNames) == "2,3");
    check("long names resolve", resolve(longNames)[longNames.find("ABCDEFGHI")] == Point{3, 4});

    // random consistent manuals: true positions first, then rules that agree with them (some names undescribed)
    std::mt19937 rng(7);
    for (int trial = 0; trial < 300; ++trial) {
        const int n = 5 + static_cast<int>(rng() % 120);
        std::vector<Point> truth(n);
        for (auto& p : truth) p = {static_cast<std::int64_t>(rng() % 2000) * 2, static_cast<std::int64_t>(rng() % 2000) * 2};
        auto name = [](int i) {
            std::string s;
            for (int v = i + 1; v > 0; v = (v - 1) / 26) s.insert(s.begin(), static_cast<char>('A' + (v - 1) % 26));
            return s;
        };
        std::string text;
        std::vector<Point> all = truth;
        const int rules = n + static_cast<int>(rng() % n);
        for (int k = 0; k < rules; ++k) {
            const int t = static_cast<int>(rng() % all.size());
            const int kind = static_cast<int>(rng() % 10);
            if (kind == 0) {
                text += std::format("{} is at {},{}\n", name(t), all[t].x, all[t].y);
            } else if (kind < 5) {
                const int a = static_cast<int>(rng() % all.size());
                const auto dx = all[t].x - all[a].x, dy = all[t].y - all[a].y;
                text += std::format("{} is {}{},{}{} from {}\n", name(t), dx < 0 ? "" : "+", dx, dy < 0 ? "" : "+", dy, name(a));
            } else {
                // T between A and B: pick A, B, and create/describe T = their midpoint (a fresh name if needed)
                const int a = static_cast<int>(rng() % all.size()), b = static_cast<int>(rng() % all.size());
                const Point m{(all[a].x + all[b].x) / 2, (all[a].y + all[b].y) / 2};
                if ((all[a].x + all[b].x) % 2 || (all[a].y + all[b].y) % 2) continue;
                all.push_back(m);
                text += std::format("{} is between {} and {}\n", name(static_cast<int>(all.size()) - 1), name(a), name(b));
            }
        }
        const auto g = parse(text);
        const auto fwd = resolve(g);
        for (int i = 0; i < static_cast<int>(all.size()); ++i) {
            const int id = g.find(name(i));
            if (id < 0) continue;
            if (fwd[id]) check("forward = truth", *fwd[id] == all[i]);
            const auto s = solve(g, id);
            if (s) check("solver = truth", *s == all[i]);
            if (fwd[id]) check("solver places what forward places", s.has_value());
        }
    }
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day07
