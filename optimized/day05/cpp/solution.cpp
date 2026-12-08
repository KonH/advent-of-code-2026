// Day 5, optimized.
//  * Every button is pre-digested at parse time into pure integer arithmetic: append = v * 10^k + A, division by a
//    constant = multiply-shift with a precomputed magic number, octal = digit extraction with shifts
//    (v & 7) + 10 * (v >> 3 & 7) + ..., digit replacement = v + (to - from) * (sum of 10^i over the positions holding
//    `from`). No strings, no std::to_string, no hashing of strings.
//  * Part 1 (depth 3): at most 1 + 9 + 81 + 729 values; a tiny open-addressing hash set on the stack.
//  * Part 2 (four-digit screen): layered BFS over the 10 000 values. Buttons are applied to a whole layer at a
//    time (one tight, auto-vectorised loop per button kind instead of a switch per value and button), and results
//    are inserted branch-free through a byte "seen" table with an extra always-seen slot 10000 for refused presses:
//    order[n] = w; n += !seen[w]; seen[w] = 1.
#include "solution.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cstring>
#include <stdexcept>

namespace day05 {

namespace {

std::int64_t toInt(std::string_view s) {
    std::int64_t v = 0;
    std::from_chars(s.data(), s.data() + s.size(), v);
    return v;
}

constexpr std::int64_t kLimit = 9999;

// base-8 digits of v read as decimal (general width)
constexpr std::int64_t octalDigits(std::int64_t v) {
    std::int64_t r = 0;
    for (std::int64_t place = 1; v > 0; v >>= 3, place *= 10) r += (v & 7) * place;
    return r;
}

std::int64_t replaceDigits(std::int64_t v, int from, int to) {  // general width
    if (v == 0) return from == 0 ? to : 0;
    std::int64_t delta = 0;
    for (std::int64_t place = 1, x = v; x > 0; x /= 10, place *= 10)
        if (x % 10 == from) delta += place;
    return v + (to - from) * delta;
}

std::int64_t replaceString(std::int64_t v, const std::string& from, const std::string& to) {
    std::string s = std::to_string(v);
    for (std::size_t pos = 0; (pos = s.find(from, pos)) != std::string::npos; pos += to.size()) s.replace(pos, from.size(), to);
    return toInt(s);
}

Button parseButton(std::string_view s) {
    if (s == "oct") return {.op = Op::Octal};
    if (s == "bksp") return {.op = Op::Backspace};
    if (s.front() == '*') return {.op = Op::Multiply, .a = toInt(s.substr(1))};
    if (s.front() == '/') {
        const std::int64_t a = toInt(s.substr(1));
        if (a <= 0) throw std::invalid_argument("division by zero");
        return {.op = Op::Divide, .a = a, .magic = ((std::uint64_t{1} << 40) + static_cast<std::uint64_t>(a) - 1) / static_cast<std::uint64_t>(a)};
    }
    if (auto arrow = s.find("->"); arrow != std::string_view::npos) {
        auto from = s.substr(0, arrow), to = s.substr(arrow + 2);
        if (from.size() == 1 && to.size() == 1) return {.op = Op::Replace, .from = from[0] - '0', .to = to[0] - '0'};
        return {.op = Op::ReplaceString, .fromStr = std::string(from), .toStr = std::string(to)};
    }
    std::int64_t scale = 1;
    for (std::size_t i = 0; i < s.size(); ++i) scale *= 10;
    return {.op = Op::Append, .a = toInt(s), .scale = scale};
}

// Tiny open-addressing set for part 1 (at most 820 values).
struct SmallSet {
    static constexpr std::size_t kCap = 4096;
    std::array<std::int64_t, kCap> slot;
    std::int64_t sum = 0;
    SmallSet() { slot.fill(-1); }
    bool insert(std::int64_t v) {
        std::size_t h = static_cast<std::size_t>((static_cast<std::uint64_t>(v) * 0x9E3779B97F4A7C15ull) >> 52);
        while (slot[h] != -1) {
            if (slot[h] == v) return false;
            h = (h + 1) & (kCap - 1);
        }
        slot[h] = v;
        sum += v;
        return true;
    }
};

}  // namespace

std::int64_t press(const Button& b, std::int64_t v) {
    switch (b.op) {
        case Op::Append: return v == 0 ? b.a : v * b.scale + b.a;
        case Op::Multiply: return v * b.a;
        case Op::Divide: return v / b.a;
        case Op::Replace: return replaceDigits(v, b.from, b.to);
        case Op::Octal: return octalDigits(v);
        case Op::Backspace: return v / 10;
        case Op::ReplaceString: return replaceString(v, b.fromStr, b.toStr);
    }
    return v;
}

Input parse(std::string_view text) {
    Input buttons;
    for (std::size_t open = text.find('['); open != std::string_view::npos; open = text.find('[', open)) {
        const auto close = text.find(']', open);
        buttons.push_back(parseButton(text.substr(open + 1, close - open - 1)));
        open = close;
    }
    return buttons;
}

namespace {

template <class F>
void layers(const Input& buttons, int presses, F&& onNew) {
    std::array<std::int64_t, 1024> a, b;  // a layer never exceeds 9^3 = 729 values
    std::int64_t* frontier = a.data();
    std::int64_t* next = b.data();
    std::size_t nf = 1, nn = 0;
    frontier[0] = 0;
    for (int step = 0; step < presses && nf; ++step) {
        nn = 0;
        for (std::size_t i = 0; i < nf; ++i)
            for (const auto& btn : buttons)
                if (const auto w = press(btn, frontier[i]); onNew(w)) next[nn++] = w;
        std::swap(frontier, next);
        nf = nn;
    }
}

}  // namespace

std::size_t reachableCount(const Input& input, int presses) {
    SmallSet set;
    std::size_t n = 1;
    set.insert(0);
    layers(input, presses, [&](std::int64_t w) { return set.insert(w) && ++n; });
    return n;
}

std::int64_t part1(const Input& input) {
    if (input.size() > 9) {  // the fixed-size layers above assume <= 9 buttons; fall back to vectors otherwise
        std::vector<std::int64_t> frontier{0}, next;
        std::vector<std::int64_t> seenList{0};
        auto contains = [&](std::int64_t w) { return std::find(seenList.begin(), seenList.end(), w) != seenList.end(); };
        for (int step = 0; step < 3; ++step) {
            next.clear();
            for (auto v : frontier)
                for (auto& b : input)
                    if (auto w = press(b, v); !contains(w)) seenList.push_back(w), next.push_back(w);
            frontier.swap(next);
        }
        std::int64_t s = 0;
        for (auto v : seenList) s += v;
        return s;
    }
    SmallSet set;
    set.insert(0);
    layers(input, 3, [&](std::int64_t w) { return set.insert(w); });
    return set.sum;
}

namespace {

// Applies one button to a whole BFS layer: the operation is fixed for the loop, so each loop is straight-line
// arithmetic over 32-bit lanes that the compiler vectorises (AVX-512); results above 9999 become 10000.
void applyLayer(const Button& b, const std::uint32_t* in, std::size_t n, std::uint32_t* out) {
    constexpr std::uint32_t kRefused = kLimit + 1;
    auto clampW = [](std::uint64_t w) { return static_cast<std::uint32_t>(w > kLimit ? kRefused : w); };
    switch (b.op) {
        case Op::Append: {
            const auto a = static_cast<std::uint64_t>(b.a), scale = static_cast<std::uint64_t>(b.scale);
            for (std::size_t i = 0; i < n; ++i) out[i] = clampW(in[i] == 0 ? a : in[i] * scale + a);
            break;
        }
        case Op::Multiply: {
            const auto a = static_cast<std::uint64_t>(b.a);
            for (std::size_t i = 0; i < n; ++i) out[i] = clampW(in[i] * a);
            break;
        }
        case Op::Divide: {
            const std::uint64_t m = b.magic;
            for (std::size_t i = 0; i < n; ++i) out[i] = static_cast<std::uint32_t>((in[i] * m) >> 40);
            break;
        }
        case Op::Backspace:
            for (std::size_t i = 0; i < n; ++i) out[i] = in[i] / 10;
            break;
        case Op::Octal:
            for (std::size_t i = 0; i < n; ++i) {
                const std::uint32_t v = in[i];
                out[i] = clampW((v & 7) + 10 * (v >> 3 & 7) + 100 * (v >> 6 & 7) + 1000 * (v >> 9 & 7) + 10000 * (v >> 12 & 7));
            }
            break;
        case Op::Replace: {
            const std::uint32_t f = static_cast<std::uint32_t>(b.from);
            const std::int32_t diff = b.to - b.from;
            for (std::size_t i = 0; i < n; ++i) {
                const std::uint32_t v = in[i];
                const std::uint32_t d0 = v % 10, d1 = v / 10 % 10, d2 = v / 100 % 10, d3 = v / 1000;
                // a digit position exists if v has that many digits (0 itself is the single digit "0")
                const std::int32_t delta = (d0 == f) + 10 * (v >= 10 && d1 == f) + 100 * (v >= 100 && d2 == f) +
                                           1000 * (v >= 1000 && d3 == f);
                const std::int64_t w = static_cast<std::int64_t>(v) + diff * delta;
                out[i] = clampW(static_cast<std::uint64_t>(w));
            }
            break;
        }
        default:
            for (std::size_t i = 0; i < n; ++i) out[i] = clampW(static_cast<std::uint64_t>(press(b, in[i])));
            break;
    }
}

}  // namespace

std::int64_t part2(const Input& input) {
    alignas(64) std::array<std::uint8_t, kLimit + 2> seen{};  // slot 10000 = "refused press", permanently seen
    alignas(64) std::array<std::uint32_t, kLimit + 2> order;   // every reached value, in BFS order (layers)
    alignas(64) std::array<std::uint32_t, kLimit + 2> results;
    seen[0] = 1;
    seen[kLimit + 1] = 1;
    order[0] = 0;
    std::size_t layerStart = 0, layerEnd = 1, tail = 1;
    while (layerStart < layerEnd) {
        const std::uint32_t* layer = order.data() + layerStart;
        const std::size_t n = layerEnd - layerStart;
        for (const auto& b : input) {
            applyLayer(b, layer, n, results.data());
            for (std::size_t i = 0; i < n; ++i) {  // branch-free insertion
                const std::uint32_t c = results[i];
                order[tail] = c;
                tail += seen[c] ^ 1;
                seen[c] = 1;
            }
        }
        layerStart = layerEnd;
        layerEnd = tail;
    }
    std::int64_t total = 0;
    for (std::size_t i = 0; i < tail; ++i) total += order[i];
    return total;
}

}  // namespace day05
