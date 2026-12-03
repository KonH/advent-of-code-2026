#include "solution.hpp"

#include <algorithm>
#include <charconv>
#include <functional>
#include <ranges>
#include <stdexcept>
#include <unordered_map>
#include <utility>

namespace day01 {

Input parse(std::string_view text) {
    Input ids;
    ids.reserve(text.size() / 4);
    const char* p = text.data();
    const char* end = p + text.size();
    while (p < end) {
        if (*p < '0' || *p > '9') { ++p; continue; }
        int v{};
        auto [next, ec] = std::from_chars(p, end, v);
        if (ec != std::errc{}) throw std::runtime_error("bad number");
        ids.push_back(v);
        p = next;
    }
    return ids;
}

namespace {

struct Entry {
    int id;
    int count;
};

std::vector<Entry> countIds(const Input& ids) {
    std::unordered_map<int, int> counts;
    counts.reserve(ids.size());
    for (int id : ids) ++counts[id];
    std::vector<Entry> entries;
    entries.reserve(counts.size());
    for (auto [id, count] : counts) entries.push_back({id, count});
    return entries;
}

// Product of the first three IDs by `countOrder` on count (ties broken by smaller ID).
template <typename CountOrder>
std::int64_t productOfThree(std::vector<Entry> entries, CountOrder countOrder) {
    std::ranges::partial_sort(entries, entries.begin() + 3, [&](const Entry& a, const Entry& b) {
        return a.count != b.count ? countOrder(a.count, b.count) : a.id < b.id;
    });
    std::int64_t product = 1;
    for (const Entry& e : entries | std::views::take(3)) product *= e.id;
    return product;
}

}  // namespace

std::int64_t part1(const Input& ids) { return productOfThree(countIds(ids), std::greater<>{}); }

std::int64_t part2(const Input& ids) { return productOfThree(countIds(ids), std::less<>{}); }

}  // namespace day01
