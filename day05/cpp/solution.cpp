#include "solution.hpp"

#include <charconv>
#include <numeric>
#include <stdexcept>

namespace day05 {

namespace {

std::int64_t toInt(std::string_view s) {
    std::int64_t v = 0;
    std::from_chars(s.data(), s.data() + s.size(), v);
    return v;
}

// Reads the base-8 digits of v as a decimal number (123 -> 173).
constexpr std::int64_t toOctalDigits(std::int64_t v) {
    std::int64_t result = 0;
    for (std::int64_t place = 1; v > 0; v /= 8, place *= 10) result += v % 8 * place;
    return result;
}
static_assert(toOctalDigits(123) == 173 && toOctalDigits(173) == 255);

std::int64_t replaceAll(std::int64_t v, const std::string& from, const std::string& to) {
    std::string s = std::to_string(v);
    for (std::size_t pos = 0; (pos = s.find(from, pos)) != std::string::npos; pos += to.size())
        s.replace(pos, from.size(), to);
    return toInt(s);
}

Button parseButton(std::string_view s) {
    if (s == "oct") return {.op = Op::Octal};
    if (s == "bksp") return {.op = Op::Backspace};
    if (s.front() == '*') return {.op = Op::Multiply, .a = toInt(s.substr(1))};
    if (s.front() == '/') return {.op = Op::Divide, .a = toInt(s.substr(1))};
    if (auto arrow = s.find("->"); arrow != std::string_view::npos)
        return {.op = Op::Replace, .from = std::string(s.substr(0, arrow)), .to = std::string(s.substr(arrow + 2))};
    std::int64_t scale = 1;
    for (std::size_t i = 0; i < s.size(); ++i) scale *= 10;
    return {.op = Op::Append, .a = toInt(s), .scale = scale};
}

}  // namespace

std::int64_t Button::press(std::int64_t v) const {
    switch (op) {
        case Op::Append: return v == 0 ? a : v * scale + a;
        case Op::Multiply: return v * a;
        case Op::Divide: return v / a;
        case Op::Replace: return replaceAll(v, from, to);
        case Op::Octal: return toOctalDigits(v);
        case Op::Backspace: return v / 10;
    }
    throw std::logic_error("unknown op");
}

// Buttons look like "[6] [*8] [/3] [1->9] [oct] [bksp]".
Input parse(std::string_view text) {
    Input buttons;
    for (std::size_t open = text.find('['); open != std::string_view::npos; open = text.find('[', open)) {
        const auto close = text.find(']', open);
        buttons.push_back(parseButton(text.substr(open + 1, close - open - 1)));
        open = close;
    }
    return buttons;
}

// Every value reachable from 0 with at most `presses` presses: breadth-first search by layers, where only values
// not seen before are expanded again (an earlier value has at least as many presses left).
std::unordered_set<std::int64_t> reachable(const Input& buttons, int presses) {
    std::unordered_set<std::int64_t> seen{0};
    std::vector<std::int64_t> frontier{0}, next;
    for (int step = 0; step < presses && !frontier.empty(); ++step) {
        next.clear();
        for (const auto v : frontier)
            for (const auto& b : buttons)
                if (const auto w = b.press(v); seen.insert(w).second) next.push_back(w);
        std::swap(frontier, next);
    }
    return seen;
}

std::int64_t part1(const Input& input) {
    const auto seen = reachable(input, 3);
    return std::reduce(seen.begin(), seen.end(), std::int64_t{0});
}

// Every value the four-digit screen can show after any number of presses: a graph search over the 10 000 possible
// screen values (nodes) where each button is an edge; a bit vector marks visited values.
std::vector<bool> reachableOnScreen(const Input& buttons) {
    std::vector<bool> seen(screenLimit + 1);
    seen[0] = true;
    std::vector<std::int64_t> stack{0};
    while (!stack.empty()) {
        const auto v = stack.back();
        stack.pop_back();
        for (const auto& b : buttons)
            if (const auto w = b.press(v); w <= screenLimit && !seen[w]) {
                seen[w] = true;
                stack.push_back(w);
            }
    }
    return seen;
}

std::int64_t part2(const Input& input) {
    const auto seen = reachableOnScreen(input);
    std::int64_t total = 0;
    for (std::int64_t v = 0; v <= screenLimit; ++v)
        if (seen[v]) total += v;
    return total;
}

}  // namespace day05
