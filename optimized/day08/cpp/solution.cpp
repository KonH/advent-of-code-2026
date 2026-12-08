// Day 8 (optimized set): the baseline follows the copies back letter by letter (16 letters x 3-6 hops, each hop
// with a square root). But a *run* of consecutive positions inside one step's block is a copy of a run of
// consecutive source positions, read backwards. So the whole password range is mapped at once: split it at block
// boundaries (rarely needed: blocks are ~55 letters long in part 1 and ~1.4e7 in part 2), map every piece to its
// reversed source range, and recurse until a range lies inside the seed, where it is copied. That is ~1 hop chain
// (one square root per hop) for all 16 letters instead of 16 chains.
#include "solution.hpp"

#include <cmath>
#include <cstring>
#include <stdexcept>

namespace day08 {

namespace {

inline std::int64_t tri(std::int64_t k) { return k * (k + 1) / 2; }

// smallest k with k(k+1)/2 >= n (n >= 1)
inline std::int64_t stepOf(std::int64_t n) {
    auto k = static_cast<std::int64_t>(std::sqrt(2.0 * static_cast<double>(n)));
    while (tri(k) < n) ++k;
    while (k > 1 && tri(k - 1) >= n) --k;
    return k;
}

// Writes the letters of positions p .. p+len-1 (1-based) to out[0], out[dir], out[2*dir], ...
// (Used directly only for seeds longer than 256 letters; see fillGrown.)
void fill(std::string_view seed, std::int64_t p, std::int64_t len, char* out, std::ptrdiff_t dir) {
    const auto L = static_cast<std::int64_t>(seed.size());
    while (len > 0) {
        if (p <= L) {  // the part inside the seed
            const std::int64_t m = std::min(len, L - p + 1);
            for (std::int64_t i = 0; i < m; ++i) out[i * dir] = seed[static_cast<std::size_t>(p - 1 + i)];
            p += m, len -= m, out += m * dir;
            continue;
        }
        const std::int64_t n = p - L;  // n-th appended letter
        const std::int64_t k = stepOf(n);
        const std::int64_t m = std::min(len, tri(k) - n + 1);  // letters left in step k's block
        const std::int64_t src = 2 * k - 1 - (n - tri(k - 1) - 1);  // source of the first one; then descending
        // positions src, src-1, ..., src-m+1  ==  ascending range [src-m+1, src] written backwards
        fill(seed, src - m + 1, m, out + (m - 1) * dir, -dir);
        p += m, len -= m, out += m * dir;
    }
}

// Like fill(), but `grown` is the extended string's prefix (>= the seed) and L is the original seed length.
void fillGrown(std::string_view grown, std::int64_t L, std::int64_t p, std::int64_t len, char* out, std::ptrdiff_t dir) {
    const auto S = static_cast<std::int64_t>(grown.size());
    while (len > 0) {
        if (p <= S) {
            const std::int64_t m = std::min(len, S - p + 1);
            for (std::int64_t i = 0; i < m; ++i) out[i * dir] = grown[static_cast<std::size_t>(p - 1 + i)];
            p += m, len -= m, out += m * dir;
            continue;
        }
        const std::int64_t n = p - L;
        const std::int64_t k = stepOf(n);
        const std::int64_t m = std::min(len, tri(k) - n + 1);
        const std::int64_t src = 2 * k - 1 - (n - tri(k - 1) - 1);
        fillGrown(grown, L, src - m + 1, m, out + (m - 1) * dir, -dir);
        p += m, len -= m, out += m * dir;
    }
}

std::int64_t toInt(std::string_view s) {
    std::int64_t v = 0;
    bool any = false;
    for (char c : s)
        if (c >= '0' && c <= '9') v = v * 10 + (c - '0'), any = true;
        else if (c != ' ' && c != '\r') throw std::runtime_error("bad number");
    if (!any) throw std::runtime_error("bad number");
    return v;
}

}  // namespace

Input parse(std::string_view text) {
    Input in;
    while (!text.empty()) {
        const auto nl = text.find('\n');
        std::string_view line = text.substr(0, nl);
        text = nl == std::string_view::npos ? std::string_view{} : text.substr(nl + 1);
        const auto colon = line.find(':');
        if (colon == std::string_view::npos) continue;
        const auto key = line.substr(0, colon);
        auto value = line.substr(colon + 1);
        while (!value.empty() && (value.front() == ' ')) value.remove_prefix(1);
        while (!value.empty() && (value.back() == ' ' || value.back() == '\r')) value.remove_suffix(1);
        if (key == "Seed") in.seed = value;
        else if (key == "Password start") in.start = toInt(value);
        else if (key == "Password length") in.length = toInt(value);
    }
    if (in.seed.size() < 2 || in.start < 1 || in.length < 0) throw std::runtime_error("bad input");
    return in;
}

std::string password(std::string_view seed, std::int64_t start, std::int64_t length) {
    // Grow the seed by whole steps while it stays <= 64 letters (a few dozen byte copies on the stack; 64 measured
    // best of 32..256). The many short blocks near the start then never need a hop of their own: fillGrown keeps
    // using the original seed length in the block formula and the grown prefix only for the final copy.
    char pre[256];
    const auto L = static_cast<std::int64_t>(seed.size());
    if (L > 256) {
        std::string out(static_cast<std::size_t>(length), '?');
        fill(seed, start, length, out.data(), 1);
        return out;
    }
    std::memcpy(pre, seed.data(), static_cast<std::size_t>(L));
    std::int64_t size = L, k = 1;
    for (; size + k <= 64; ++k) {
        for (std::int64_t j = 0; j < k; ++j) pre[size + j] = pre[2 * k - 2 - j];
        size += k;
    }
    std::string out(static_cast<std::size_t>(length), '?');
    fillGrown(std::string_view(pre, static_cast<std::size_t>(size)), L, start, length, out.data(), 1);
    return out;
}

std::string extend(std::string s, int steps) {
    for (int k = 1; k <= steps; ++k)
        for (int j = 0; j < k; ++j) s += s[static_cast<std::size_t>(2 * k - 2 - j)];
    return s;
}

std::string part1(const Input& in) { return password(in.seed, in.start, in.length); }
std::string part2(const Input& in) { return password(in.seed, in.start + part2Offset, in.length); }

}  // namespace day08
