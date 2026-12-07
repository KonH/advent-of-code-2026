// Puzzle examples, runnable from the release binary via --self-test.
#include <optional>
#include <print>
#include <string>
#include <string_view>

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

// Not from the statement: X needs reasoning "backwards" (M is known, so its halves P and Q, whose difference is known,
// can be located, and X hangs off Q). The forward-only resolver of part 1 cannot do this.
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
    auto at = [&](const char* name) { return pos[in.ids.at(name)]; };
    check("example B", at("B") == Point{10623, 13546});
    check("example D", at("D") == Point{10501, 13717});
    check("example C", at("C") == Point{10410, 13777});
    check("example G (unknown H)", !at("G").has_value());
    check("part1 example", part1(in) == "10185,13797");
    const auto solved = solveAll(in);
    for (const auto& [name, id] : in.ids) {
        const auto it = solved.find(id);
        const auto got = it == solved.end() ? std::nullopt : std::optional(Point{it->second.x.num, it->second.y.num});
        check("solver agrees with resolver: " + name, got == pos[id]);
    }
    const auto back = parse(backwards);
    check("forward resolver cannot place X", !resolve(back)[back.ids.at("X")].has_value());
    check("part2 backwards example", part2(back) == "3,8");
    check("Z stays unknown", !solveAll(back).contains(back.ids.at("Z")));
    std::println("self-test: {}", failures == 0 ? "OK" : "FAILED");
    return failures == 0 ? 0 : 1;
}

}  // namespace day07
