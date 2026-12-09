// Day 9 (optimized set). Same model as the baseline – every tile side is connected / not connected / unknown – but:
//  * one int32 per tile holds both masks (yes in bits 0-3, no in bits 4-7), so a 256-entry table gives the whole
//    degree rule (contradiction, sides to connect, sides to block) in one lookup, and a side is always written on
//    both tiles at once (no mirroring pass);
//  * part 2 adds the classic loop-puzzle rule to the propagation: every partial path knows its other end
//    (`end`, `len` at the two endpoints); when a connection makes two endpoints of the same path neighbours and the
//    path does not yet contain every tile, the side between them is blocked at once (it would close a short loop).
//    This deduction removes almost all guessing, so the search is tiny;
//  * all state lives in one int array with an undo trail (index, old value); a failed guess only empties the work
//    stack (no O(n) clearing), and the search stops at the first complete loop (the puzzle guarantees uniqueness).
#include "solution.hpp"

#include <array>
#include <bit>
#include <cstring>
#include <memory>
#if defined(__AVX512VBMI__) && defined(__AVX512BW__) && defined(__AVX512BITALG__)
#define DAY09_AVX512 1
#include <immintrin.h>
#endif

namespace day09 {

namespace {

constexpr std::array<std::uint8_t, 256> makeCodeTable() {
    std::array<std::uint8_t, 256> t{};
    for (auto& v : t) v = kDamaged;  // anything unknown is treated as a damaged trace
    t['#'] = kObst;
    t['|'] = 0b0101;
    t['-'] = 0b1010;
    t['F'] = 0b0110;
    t['7'] = 0b1100;
    t['L'] = 0b0011;
    t['J'] = 0b1001;
    return t;
}
constexpr auto kCode = makeCodeTable();

constexpr std::array<std::int64_t, 16> makeCost() {
    std::array<std::int64_t, 16> c{};
    c[0b0101] = 2;
    c[0b1010] = 3;
    c[0b0110] = 5;
    c[0b1100] = 7;
    c[0b0011] = 11;
    c[0b1001] = 13;
    return c;
}
constexpr auto kCost = makeCost();

// Degree rule for state = yes | no << 4: bit 15 = contradiction, bits 0-3 = sides to connect, bits 4-7 = sides to block.
constexpr std::array<std::uint16_t, 256> makeAct() {
    std::array<std::uint16_t, 256> a{};
    for (int s = 0; s < 256; ++s) {
        const int y = s & 15, m = s >> 4;
        if (s == 0xFF) continue;  // obstruction
        if (y & m) { a[s] = 0x8000; continue; }
        const int f = 15 & ~(y | m);
        const int py = std::popcount(static_cast<unsigned>(y)), pf = std::popcount(static_cast<unsigned>(f));
        if (py > 2 || py + pf < 2) a[s] = 0x8000;
        else if (py == 2 && f) a[s] = static_cast<std::uint16_t>(f << 4);
        else if (py + pf == 2 && f) a[s] = static_cast<std::uint16_t>(f);
    }
    return a;
}
constexpr auto kAct = makeAct();

// kMirror[a][d]: what an action a (sides to connect | sides to block << 4) writes on the neighbour in direction d.
constexpr std::array<std::array<std::uint8_t, 4>, 256> makeMirror() {
    std::array<std::array<std::uint8_t, 4>, 256> t{};
    for (int a = 0; a < 256; ++a)
        for (int d = 0; d < 4; ++d)
            t[a][d] = static_cast<std::uint8_t>(((a >> d) & 1 ? 1 << (d ^ 2) : 0) | ((a >> (d + 4)) & 1 ? 16 << (d ^ 2) : 0));
    return t;
}
constexpr auto kMirror = makeMirror();

constexpr int opp(int d) { return d ^ 2; }

// What a neighbour with code q contributes to the facing side of a damaged tile: an obstruction blocks it, a given
// piece connects it if the piece points back (bit `back` of q), otherwise blocks it; a damaged neighbour gives nothing.
// Written as byte selects so that GCC vectorizes the loop (64 tiles per AVX-512 step).
inline std::uint8_t facing(std::uint8_t q, int back, std::uint8_t yes, std::uint8_t no) {
    const std::uint8_t piece = static_cast<std::uint8_t>(q - 1) < 15 ? ((q >> back) & 1 ? yes : no) : 0;
    return static_cast<std::uint8_t>((q == kObst ? no : 0) | piece);
}

// Initial side masks from the given pieces, obstructions and given neighbours. Border tiles are obstructions.
// Obstructions get 0xFF ("all sides connected and blocked"): no free side, so the degree rule never fires there.
void initialState(const Input& in, std::uint8_t* __restrict st) {
    const int s = in.stride, n = static_cast<int>(in.code.size());
    const std::uint8_t* __restrict c = in.code.data();
    for (int i = 0; i < s; ++i) st[i] = 0xFF, st[n - 1 - i] = 0xFF;
    for (int i = s; i < n - s; ++i) {
        const std::uint8_t k = c[i];
        const std::uint8_t nb = facing(c[i - s], 2, 0x01, 0x10) | facing(c[i + 1], 3, 0x02, 0x20) |
                                facing(c[i + s], 0, 0x04, 0x40) | facing(c[i - 1], 1, 0x08, 0x80);
        const std::uint8_t own = k == kObst ? std::uint8_t{0xFF} : static_cast<std::uint8_t>(k | ((~k & 15) << 4));
        st[i] = k == kDamaged ? nb : own;
    }
}

inline std::uint8_t pop4(std::uint8_t x) {
    return static_cast<std::uint8_t>((x & 1) + ((x >> 1) & 1) + ((x >> 2) & 1) + ((x >> 3) & 1));
}

// Degree rule as byte arithmetic (vectorizable): sides to connect | sides to block << 4; 0 when nothing follows
// (also for obstructions and for contradictions, which are detected separately).
inline std::uint8_t action(std::uint8_t v) {
    const std::uint8_t y = v & 15, f = static_cast<std::uint8_t>(~(v | (v >> 4)) & 15);
    const std::uint8_t py = pop4(y), pf = pop4(f);
    const std::uint8_t block = py == 2 ? static_cast<std::uint8_t>(f << 4) : 0;
    const std::uint8_t connect = (py < 2 && py + pf == 2) ? f : 0;
    return block | connect;
}

}  // namespace

Input parse(std::string_view text) {
    Input in;
    const auto* p = reinterpret_cast<const unsigned char*>(text.data());
    const std::size_t len = text.size();
    // Fast path: a complete grid with '\n' line ends; otherwise the general path below.
    const void* nl = std::memchr(p, '\n', len);
    const std::size_t w = nl ? static_cast<std::size_t>(static_cast<const unsigned char*>(nl) - p) : len;
    bool grid = w > 0 && (len % (w + 1) == 0 || len % (w + 1) == w);
    std::size_t h = grid ? (len + 1) / (w + 1) : 0;
    for (std::size_t r = 0; grid && r + 1 < h; ++r) grid = p[r * (w + 1) + w] == '\n';
    if (grid && std::memchr(p, '\r', len)) grid = false;
    if (!grid) {
        // General path: split lines, trim spaces / '\r', drop empty lines, pad short lines with obstructions.
        std::vector<std::string_view> rows;
        std::size_t start = 0;
        while (start <= len) {
            std::size_t e = start;
            while (e < len && p[e] != '\n') ++e;
            std::size_t a = start, b = e;
            while (a < b && (p[a] == ' ' || p[a] == '\r')) ++a;
            while (b > a && (p[b - 1] == ' ' || p[b - 1] == '\r')) --b;
            if (b > a) rows.emplace_back(text.data() + a, b - a);
            start = e + 1;
        }
        std::size_t width = 0;
        for (auto r : rows) width = std::max(width, r.size());
        in.height = static_cast<int>(rows.size());
        in.width = static_cast<int>(width);
        in.stride = in.width + 2;
        in.code.assign(static_cast<std::size_t>(in.stride) * (in.height + 2), kObst);
        for (int r = 0; r < in.height; ++r)
            for (std::size_t c = 0; c < rows[r].size(); ++c)
                in.code[(r + 1) * in.stride + c + 1] = kCode[static_cast<unsigned char>(rows[r][c])];
        return in;
    }
    in.height = static_cast<int>(h);
    in.width = static_cast<int>(w);
    in.stride = in.width + 2;
    in.code.assign(static_cast<std::size_t>(in.stride) * (in.height + 2), kObst);
    std::uint8_t* dst = in.code.data() + in.stride + 1;
    for (std::size_t r = 0; r < h; ++r, dst += in.stride) {
        const unsigned char* src = p + r * (w + 1);
        for (std::size_t c = 0; c < w; ++c) dst[c] = kCode[src[c]];
    }
    return in;
}

namespace {

// Local rules only (mirroring + degree rule) until nothing changes; st must hold the initial state.
// Phase 1 – synchronous sweeps: compute every tile's action into `act`, then OR each action into its own tile and
// the mirrored bits into the four neighbours. Both passes are straight byte loops that GCC vectorizes, so a sweep
// over the 20 000 tiles costs a few microseconds; my input reaches the fixpoint after 20 sweeps.
// Phase 2 (only for boards that need more than kMaxSweeps sweeps) – a work-list over the remaining tiles.
// A contradiction (invalid board or impossible guess) is never applied; callers detect it with kAct if needed.
constexpr int kMaxSweeps = 48;

constexpr std::array<std::uint8_t, 256> makeAct8() {
    std::array<std::uint8_t, 256> t{};
    for (int v = 0; v < 256; ++v) t[v] = static_cast<std::uint8_t>(kAct[v] & 0x8000 ? 0 : kAct[v]);
    return t;
}
constexpr auto kAct8 = makeAct8();

// dst[k] = table[src[k]] for k < count (dst may be null: only the OR is wanted); returns the OR of all looked-up
// bytes. With AVX-512 VBMI the 256-entry table is looked up 64 tiles at a time by two 128-byte permutes
// (vpermi2b) selected by the top bit of the index.
std::uint8_t lookupOr(const std::array<std::uint8_t, 256>& table, const std::uint8_t* __restrict src,
                      std::uint8_t* __restrict dst, int count) {
    int k = 0;
    std::uint8_t acc = 0;
#if DAY09_AVX512
    const __m512i t0 = _mm512_loadu_si512(table.data()), t1 = _mm512_loadu_si512(table.data() + 64);
    const __m512i t2 = _mm512_loadu_si512(table.data() + 128), t3 = _mm512_loadu_si512(table.data() + 192);
    __m512i any = _mm512_setzero_si512();
    for (; k + 64 <= count; k += 64) {
        const __m512i v = _mm512_loadu_si512(src + k);
        const __m512i lo = _mm512_permutex2var_epi8(t0, v, t1);
        const __m512i hi = _mm512_permutex2var_epi8(t2, v, t3);
        const __m512i a = _mm512_mask_blend_epi8(_mm512_movepi8_mask(v), lo, hi);
        if (dst) _mm512_storeu_si512(dst + k, a);
        any = _mm512_or_si512(any, a);
    }
    alignas(64) std::uint8_t lanes[64];
    _mm512_store_si512(lanes, any);
    for (const std::uint8_t l : lanes) acc |= l;
#endif
    for (; k < count; ++k) {
        const std::uint8_t a = table[src[k]];
        if (dst) dst[k] = a;
        acc |= a;
    }
    return acc;
}

constexpr std::array<std::uint8_t, 256> makeBad() {
    std::array<std::uint8_t, 256> t{};
    for (int v = 0; v < 256; ++v) t[v] = (kAct[v] & 0x8000) ? 1 : 0;
    return t;
}
constexpr auto kBad = makeBad();

constexpr std::array<std::uint8_t, 256> makeOne() {
    std::array<std::uint8_t, 256> t{};
    for (int v = 0; v < 255; ++v) t[v] = std::popcount(static_cast<unsigned>(v & 15)) == 1 ? 1 : 0;
    return t;
}
constexpr auto kOneConnection = makeOne();

void localFixpoint(const Input& in, std::uint8_t* __restrict st, std::uint8_t* __restrict act,
                   std::int32_t* stack, std::uint8_t* queued) {
    const int s = in.stride, n = static_cast<int>(in.code.size());
    for (int sweep = 0; sweep < kMaxSweeps; ++sweep) {
        if (!lookupOr(kAct8, st + s, act + s, n - 2 * s)) return;
        for (int i = s; i < n - s; ++i)
            st[i] |= static_cast<std::uint8_t>(act[i] | ((act[i - 1] & 0x22) << 2) | ((act[i + 1] & 0x88) >> 2) |
                                               ((act[i - s] & 0x44) >> 2) | ((act[i + s] & 0x11) << 2));
    }
    const int off[4] = {-s, 1, s, -1};
    int top = 0;
    for (int i = s; i < n - s; ++i) {
        const int c = action(st[i]) != 0;
        stack[top] = i;
        top += c;
        queued[i] = static_cast<std::uint8_t>(c);
    }
    while (top > 0) {
        const int i = stack[--top];
        queued[i] = 0;
        const std::uint8_t a = action(st[i]);
        st[i] |= a;
        for (int d = 0; d < 4; ++d) {
            const int j = i + off[d];
            st[j] |= kMirror[a][d];
            const int c = (action(st[j]) != 0) & (queued[j] ^ 1) & (a != 0);
            stack[top] = j;
            top += c;
            queued[j] |= static_cast<std::uint8_t>(c);
        }
    }
}



// Sum of cost × (1 + row + 1000 × column) over the decided tiles (all four sides known); obstructions cost 0.
// Per row: (1 + row) × Σ cost + 1000 × Σ cost × column; with AVX-512 the costs of 64 tiles come from one vpshufb,
// Σ cost from vpsadbw and Σ cost × column from vpmaddubsw (columns as unsigned bytes, so rows up to 256 wide).
std::int64_t boardCost(const Input& in, const std::uint8_t* st) {
    std::int64_t total = 0;
    int r0 = 0;
#if DAY09_AVX512
    if (in.width <= 256) {
        alignas(16) std::uint8_t lut[16];
        for (int k = 0; k < 16; ++k) lut[k] = static_cast<std::uint8_t>(kCost[k]);
        alignas(64) std::uint8_t lanes[64];
        for (int k = 0; k < 64; ++k) lanes[k] = static_cast<std::uint8_t>(k);
        const __m512i costLut = _mm512_broadcast_i32x4(_mm_load_si128(reinterpret_cast<const __m128i*>(lut)));
        const __m512i lane = _mm512_load_si512(lanes), low = _mm512_set1_epi8(0x0F), ones = _mm512_set1_epi16(1);
        for (; r0 < in.height; ++r0) {
            const std::uint8_t* row = st + (r0 + 1) * in.stride + 1;
            __m512i acc1 = _mm512_setzero_si512(), acc2 = _mm512_setzero_si512();
            for (int c0 = 0; c0 < in.width; c0 += 64) {
                const int rem = in.width - c0;
                const __mmask64 m = rem >= 64 ? ~__mmask64{0} : (__mmask64{1} << rem) - 1;
                const __m512i v = _mm512_maskz_loadu_epi8(m, row + c0);
                const __m512i known = _mm512_and_si512(_mm512_or_si512(v, _mm512_srli_epi16(v, 4)), low);
                const __mmask64 dec = _mm512_mask_cmpeq_epi8_mask(m, known, low);
                const __m512i cost = _mm512_maskz_shuffle_epi8(dec, costLut, _mm512_and_si512(v, low));
                acc1 = _mm512_add_epi64(acc1, _mm512_sad_epu8(cost, _mm512_setzero_si512()));
                const __m512i col = _mm512_add_epi8(lane, _mm512_set1_epi8(static_cast<char>(c0)));
                acc2 = _mm512_add_epi32(acc2, _mm512_madd_epi16(_mm512_maddubs_epi16(col, cost), ones));
            }
            total += (1 + r0) * _mm512_reduce_add_epi64(acc1) + 1000LL * _mm512_reduce_add_epi32(acc2);
        }
    }
#endif
    for (int r = r0; r < in.height; ++r) {
        const std::uint8_t* row = st + (r + 1) * in.stride + 1;
        for (int c = 0; c < in.width; ++c) {
            const int v = row[c];
            if (((v | (v >> 4)) & 15) == 15) total += kCost[v & 15] * (1 + r + 1000LL * c);
        }
    }
    return total;
}

// Index of the first tile at or after `from` (before `to`) with an unknown east or south side, or -1.
int firstOpen(const std::uint8_t* st, int from, int to) {
    int i = from;
#if DAY09_AVX512
    const __m512i low = _mm512_set1_epi8(0x0F), es = _mm512_set1_epi8(0x06);
    for (; i + 64 <= to; i += 64) {
        const __m512i v = _mm512_loadu_si512(st + i);
        const __m512i known = _mm512_or_si512(v, _mm512_and_si512(_mm512_srli_epi16(v, 4), low));
        const __mmask64 open = _mm512_test_epi8_mask(_mm512_andnot_si512(known, es), es);
        if (open) return i + static_cast<int>(_tzcnt_u64(open));
    }
#endif
    for (; i < to; ++i)
        if (~(st[i] | (st[i] >> 4)) & 6) return i;
    return -1;
}

// Tiles (non-obstructions) and tiles with at least one connection.
void countTiles(const std::uint8_t* st, int n, int& tiles, int& connected) {
    int i = 0;
    tiles = connected = 0;
#if DAY09_AVX512
    const __m512i all = _mm512_set1_epi8(static_cast<char>(0xFF)), low = _mm512_set1_epi8(0x0F);
    for (; i + 64 <= n; i += 64) {
        const __m512i v = _mm512_loadu_si512(st + i);
        const __mmask64 tile = _mm512_cmpneq_epi8_mask(v, all);
        tiles += static_cast<int>(_mm_popcnt_u64(tile));
        connected += static_cast<int>(_mm_popcnt_u64(_mm512_mask_test_epi8_mask(tile, v, low)));
    }
#endif
    for (; i < n; ++i) {
        tiles += st[i] != 0xFF;
        connected += st[i] != 0xFF && (st[i] & 15) != 0;
    }
}

// Appends every tile in [from, to) with exactly one connection to `out`; returns the count.
int pathEnds(const std::uint8_t* st, int from, int to, std::int32_t* out) {
    int k = 0, i = from;
#if DAY09_AVX512
    const __m512i low = _mm512_set1_epi8(0x0F), one = _mm512_set1_epi8(1), all = _mm512_set1_epi8(static_cast<char>(0xFF));
    for (; i + 64 <= to; i += 64) {
        const __m512i v = _mm512_loadu_si512(st + i);
        const __m512i deg = _mm512_popcnt_epi8(_mm512_and_si512(v, low));
        for (std::uint64_t m = _mm512_mask_cmpeq_epi8_mask(_mm512_cmpneq_epi8_mask(v, all), deg, one); m; m &= m - 1)
            out[k++] = i + static_cast<int>(_tzcnt_u64(m));
    }
#endif
    for (; i < to; ++i)
        if (st[i] != 0xFF && std::popcount(static_cast<unsigned>(st[i] & 15)) == 1) out[k++] = i;
    return k;
}

}  // namespace

std::int64_t part1(const Input& in) {
    const int n = static_cast<int>(in.code.size());
    std::vector<std::uint8_t> stv(n), actv(n, 0);
    std::vector<std::int32_t> stackv(n + 4);
    std::vector<std::uint8_t> queuedv(n, 0);
    std::uint8_t* st = stv.data();
    initialState(in, st);
    localFixpoint(in, st, actv.data(), stackv.data(), queuedv.data());
    return boardCost(in, st);
}

namespace {

// Part 2: local rules + path-end rule, depth-first search with an undo trail for whatever is left.
class Loop {
public:
    explicit Loop(const Input& in)
        : in_(in), s_(in.stride), n_(static_cast<int>(in.code.size())), st_(std::make_unique_for_overwrite<std::uint8_t[]>(n_)),
          end_(std::make_unique_for_overwrite<std::int32_t[]>(n_)), len_(std::make_unique_for_overwrite<std::int32_t[]>(n_)),
          stack_(n_ + 4),
          queued_(n_, 0) {
        off_[0] = -s_, off_[1] = 1, off_[2] = s_, off_[3] = -1;
    }

    std::int64_t solve() {
        std::uint8_t* st = st_.get();
        initialState(in_, st);
        // The local rules alone are exactly part 1; run them with the fast loop first.
        {
            std::vector<std::uint8_t> act(n_, 0);
            localFixpoint(in_, st, act.data(), stack_.data(), queued_.data());
        }
        if (lookupOr(kBad, st, nullptr, n_)) return 0;  // contradiction: not a valid board
        int connected = 0;  // tiles with at least one connection
        countTiles(st, n_, tiles_, connected);
        // Ends of paths of known connections: tiles with exactly one connection.
        std::vector<std::int32_t> ends(n_);
        const int ne = pathEnds(st, s_, n_ - s_, ends.data());
        // Walk every path from one end to the other (one neighbour hop per tile) and store the partner end and the
        // length at both ends. One hop is a dependency chain (load, mask, tzcnt, offset, add), so eight walkers run
        // side by side and a walker that reaches its far end immediately takes the next unvisited end. A path whose
        // second end is taken while the first walk is still running is simply walked twice (same values).
        std::vector<std::uint8_t> done(n_, 0);
        const int off5[5] = {off_[0], off_[1], off_[2], off_[3], 0};
        constexpr int kWalkers = 8;
        int wStart[kWalkers], wCur[kWalkers], wIn[kWalkers], wLen[kWalkers];
        int k = 0, active = 0;
        // A walker's state: current tile, the side it came in by (as a bit) and the tiles counted so far. A parked
        // walker sits on a border obstruction with every side marked "came in", so it never moves.
        auto start = [&](int w) {
            while (k < ne && done[ends[k]]) ++k;
            if (k == ne) { wStart[w] = wCur[w] = 0; wIn[w] = 15; wLen[w] = 0; return false; }
            const int e = ends[k++];
            const int d0 = std::countr_zero(static_cast<unsigned>(st[e] & 15));
            done[e] = 1;
            wStart[w] = e, wCur[w] = e + off5[d0], wIn[w] = 1 << opp(d0), wLen[w] = 2;
            return true;
        };
        for (int w = 0; w < kWalkers; ++w) active += start(w);
        while (active > 0) {
            for (int w = 0; w < kWalkers; ++w) {
                const unsigned rest = (st[wCur[w]] & 15u) & ~static_cast<unsigned>(wIn[w]);
                if (rest) {
                    wCur[w] += off5[std::countr_zero(rest)];
                    wIn[w] = static_cast<int>(((rest << 2) | (rest >> 2)) & 15u);
                    ++wLen[w];
                } else if (wIn[w] != 15) {  // arrived at the far end
                    const int a0 = wStart[w], b0 = wCur[w];
                    done[b0] = 1;
                    end_[a0] = b0, end_[b0] = a0;
                    len_[a0] = wLen[w], len_[b0] = wLen[w];
                    active -= !start(w);
                }
            }
        }
        int covered = 0;  // tiles on paths, each path counted from its smaller end
        for (int q = 0; q < ne; ++q) covered += end_[ends[q]] > ends[q] ? len_[ends[q]] : 0;
        if (covered != connected) return closedLoop(connected);  // some connections already form a closed loop
        // Path-end rule for the paths found: two ends of one path that are neighbours must not be connected.
        for (int q = 0; q < ne; ++q) {
            const int i = ends[q], e = end_[i];
            if (e <= i || len_[i] >= tiles_) continue;  // each path once (from its smaller end)
            const int diff = e - i;
            const int d = diff == 1 ? 1 : diff == s_ ? 2 : -1;
            if (d >= 0 && !((st[i] | (st[i] >> 4)) & (1 << d)) && !setSide(i, d, false)) return 0;
        }
        if (!propagate()) return 0;
        record_ = true;  // from here on every change is undoable
        return search(s_) ? answer_ : 0;
    }

private:
    // A closed loop among the known connections is only valid if it is the complete answer.
    std::int64_t closedLoop(int connected) {
        if (connected != tiles_) return 0;
        for (int i = s_; i < n_ - s_; ++i)
            if (st_[i] != 0xFF && std::popcount(static_cast<unsigned>(st_[i] & 15)) != 2) return 0;
        int start = s_;
        while (st_[start] == 0xFF) ++start;
        int cur = start, dir = std::countr_zero(static_cast<unsigned>(st_[start] & 15)), len = 0;
        do {
            cur += off_[dir];
            ++len;
            dir = std::countr_zero((st_[cur] & 15) & ~(1u << opp(dir)));
        } while (cur != start);
        return len == tiles_ ? search(s_) ? answer_ : 0 : 0;
    }

    // Trail entry: idx < n → st_, idx < 2n → end_, else len_.
    void setSt(int i, int v) {
        if (record_) trail_.push_back({i, st_[i]});
        st_[i] = static_cast<std::uint8_t>(v);
    }
    void setEnd(int i, int v) {
        if (record_) trail_.push_back({n_ + i, end_[i]});
        end_[i] = v;
    }
    void setLen(int i, int v) {
        if (record_) trail_.push_back({2 * n_ + i, len_[i]});
        len_[i] = v;
    }
    void push(int i) {
        if (!queued_[i] && kAct[st_[i]] != 0) { queued_[i] = 1; stack_[top_++] = i; }
    }
    void clearStack() {
        while (top_ > 0) queued_[stack_[--top_]] = 0;
    }

    // Path bookkeeping for a new connection a-b (both had degree <= 1 before it).
    // A tile that had no connection before (one now) is a path of its own: end = itself, length 1 (end_/len_ are
    // only meaningful at path ends, so they are never initialised for the other tiles).
    bool join(int a, int b) {
        const bool soloA = std::popcount(static_cast<unsigned>(st_[a] & 15)) == 1;
        const bool soloB = std::popcount(static_cast<unsigned>(st_[b] & 15)) == 1;
        const int ea = soloA ? a : end_[a], eb = soloB ? b : end_[b];
        if (ea == b) return len_[a] == tiles_;  // closes a loop: only the loop through every tile is allowed
        const int l = (soloA ? 1 : len_[a]) + (soloB ? 1 : len_[b]);
        setEnd(ea, eb);
        setEnd(eb, ea);
        setLen(ea, l);
        setLen(eb, l);
        if (l < tiles_) {  // path-end rule: the two new endpoints must not be joined directly
            const int diff = eb - ea;
            int d = -1;
            if (diff == 1) d = 1; else if (diff == -1) d = 3; else if (diff == s_) d = 2; else if (diff == -s_) d = 0;
            if (d >= 0) {
                // (if that side is already connected it is the connection a-b itself: both were single tiles)
                const int v = st_[ea];
                if (!((v | (v >> 4)) & (1 << d))) return setSide(ea, d, false);
            }
        }
        return true;
    }

    // Writes side d of tile i (and the opposite side of its neighbour); false on a contradiction.
    bool setSide(int i, int d, bool connect) {
        const int j = i + off_[d];
        const int vi = st_[i], vj = st_[j];
        if (connect) {
            if ((vi & (16 << d)) || (vj & (16 << opp(d)))) return false;
            if (std::popcount(static_cast<unsigned>(vi & 15)) >= 2 || std::popcount(static_cast<unsigned>(vj & 15)) >= 2)
                return false;
            setSt(i, vi | (1 << d));
            setSt(j, vj | (1 << opp(d)));
            push(i);
            push(j);
            return join(i, j);
        }
        if ((vi & (1 << d)) || (vj & (1 << opp(d)))) return false;
        setSt(i, vi | (16 << d));
        setSt(j, vj | (16 << opp(d)));
        push(i);
        push(j);
        return true;
    }

    bool propagate() {
        while (top_ > 0) {
            const int i = stack_[--top_];
            queued_[i] = 0;
            const std::uint16_t a = kAct[st_[i]];
            if (a == 0) continue;
            if (a & 0x8000) { clearStack(); return false; }
            for (unsigned bits = (a | (a >> 4)) & 15; bits; bits &= bits - 1) {
                const int d = std::countr_zero(bits);
                const int v = st_[i];
                if ((v | (v >> 4)) & (1 << d)) continue;  // decided meanwhile (by a join)
                if (!setSide(i, d, (a >> d) & 1)) { clearStack(); return false; }
            }
        }
        return true;
    }

    void undo(std::size_t mark) {
        for (std::size_t k = trail_.size(); k > mark; --k) {
            const auto [idx, old] = trail_[k - 1];
            if (idx < n_) st_[idx] = static_cast<std::uint8_t>(old);
            else if (idx < 2 * n_) end_[idx - n_] = old;
            else len_[idx - 2 * n_] = old;
        }
        trail_.resize(mark);
    }

    // Depth-first search over the still unknown sides (east / south of each tile, row-major from `from`); on my
    // input the propagation already decides every side, so this only scans once and sums the costs.
    bool search(int from) {
        const int i = firstOpen(st_.get(), from, n_ - s_);
        if (i < 0) {
            answer_ = boardCost(in_, st_.get());
            return true;
        }
        const int d = (~(st_[i] | (st_[i] >> 4)) & 2) ? 1 : 2;
        const std::size_t mark = trail_.size();
        for (const bool connect : {true, false}) {
            if (setSide(i, d, connect) && propagate() && search(i)) return true;
            clearStack();
            undo(mark);
        }
        return false;
    }

    struct Change {
        std::int32_t idx, old;
    };

    const Input& in_;
    int s_, n_;
    int off_[4]{};
    std::unique_ptr<std::uint8_t[]> st_;  // all three are fully written before being read
    std::unique_ptr<std::int32_t[]> end_, len_;
    std::vector<std::int32_t> stack_;
    std::vector<std::uint8_t> queued_;
    int top_ = 0;
    int tiles_ = 0;
    bool record_ = false;
    std::vector<Change> trail_;
    std::int64_t answer_ = 0;
};

}  // namespace

std::int64_t part2(const Input& in) { return Loop(in).solve(); }

}  // namespace day09
