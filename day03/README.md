# Day 3: Foggy Forest

[Puzzle page](https://adventofcode.com/2026/day/3) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

The input is a square-ish map (141 × 141) of trees (`#`) and empty ground (`.`).

* **Part 1** – count all axis-aligned squares (side ≥ 1) whose four corners are trees.
* **Part 2** – count squares of *any* rotation whose four corners are trees (corners are lattice points, e.g. the
  square with corners (0,1), (3,0), (4,3), (1,4)).

## Approach

Describe a square by one corner `p` and an edge vector `v = (dx, dy)` (column, row); the other corners are
`p + v`, `p + v + rot(v)`, `p + rot(v)` with `rot(dx, dy) = (−dy, dx)`. Every lattice square has exactly one edge
vector with `dx ≥ 1, dy ≥ 0`, so enumerating those vectors counts each square exactly once:

* **Part 1** = vectors `(s, 0)` only (grid-aligned squares),
* **Part 2** = all vectors with `dx ≥ 1, dy ≥ 0, dx + dy < min(H, W)` (a square spans `dx + dy` rows and columns).

For a fixed vector and a fixed base row `r`, the four corners lie in rows `r`, `r+dy`, `r+dx+dy`, `r+dx` at
column offsets `0`, `+dx`, `+dx−dy`, `−dy`. Each map row is stored as a bit set, so **all columns are tested at once**:
`row[r] & (row[r+dy] >> dx) & (row[r+dx+dy] >> (dx−dy)) & (row[r+dx] << dy)`, and a popcount gives the number of
squares. That is ~10 000 vectors × ~140 rows × 3 machine words – about 4 M word operations for part 2 instead of
iterating over all ~1.2 M tree pairs with lookups.

Correctness was cross-checked against a straightforward brute force (all tree pairs as edges) on the real input
and on random maps in the Go tests.

## Implementation notes per language

| | C# (.NET, Native AOT) | C++23 | Go |
|---|---|---|---|
| Row representation | `ulong[]` per row inside a `record Forest` | `std::bitset<192>` per row | `[]uint64` per row |
| Shifts | `Window(row, w, k)` computes only the needed 64-bit word of a shifted row (local static helper, `ReadOnlySpan<ulong>`) | whole-bitset `operator>>` / `operator<<` | `window(row, w, k)` like C# |
| Popcount | `BitOperations.PopCount` (hardware `popcnt`) | `std::bitset::count()` | `math/bits.OnesCount64` |
| Part 1 | LINQ `Enumerable.Range(...).Sum(...)` over side lengths | plain loop | plain loop |
| Tests | `--self-test` with all statement examples | `--self-test` | `go test`: examples + random maps vs. brute force for both parts |

Differences: C# and Go compute each shifted word on demand (no temporary bit sets), while the idiomatic C++
version uses `std::bitset` value semantics: every `>>`/`<<` materialises a new 3-word bit set with a generic
shift loop. That is the most readable code but costs more per operation, which is why C++ is *not* the fastest
here: C# Native AOT wins part 2 (≈7.6 ms vs ≈11.7 ms for C++ and ≈12.4 ms for Go). A hand-rolled word window
(as in C#/Go) would remove that overhead in C++. Go's `window` uses a small closure for bounds-checked word access,
and Go's more conservative inliner and bounds checks are the most likely reason it trails C# here.
C++ is compiled with `-march=x86-64-v2` so that, like .NET Native AOT (x86-64-v2 baseline) and Go (runtime CPU
detection), it uses the hardware `popcnt` instruction.

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All three implementations produce identical answers on the real input (answers are not published
because the input is private).

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-03T08:37:14+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
Toolchains: .NET 10.0.404 (Native AOT), g++ (Debian 14.2.0-19) 14.2.0, go version go1.27.3 linux/amd64.

* **In-process**: the input file is read once, then parse / part 1 / part 2 are each timed separately
  over 1000 iterations with the language's monotonic clock; the **median** is reported.
* **Process**: `hyperfine 1.19.0` with `-N --warmup 5 --min-runs 30`, i.e. full program run
  (process start-up, runtime init, file read, parse, both parts, output).

| Language | Parse, µs | Part 1, µs | Part 2, µs | Parse+P1+P2, µs | Process mean ± σ, ms | Process min, ms |
|---|---:|---:|---:|---:|---:|---:|
| C# | 73.55 | 148.8 | 7641.7 | 7864.1 | 10.40 ± 1.47 | 9.03 |
| C++ | 40.23 | 189.2 | 11701.7 | 11931.1 | 13.30 ± 0.56 | 12.17 |
| Go | 62.70 | 238.0 | 12350.7 | 12651.4 | 14.55 ± 0.91 | 13.12 |

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 600
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 3: parse, in-process median (µs, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, µs" 0 --> 90
    bar [73.5, 40.2, 62.7]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 600
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 3: part 1, in-process median (µs, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, µs" 0 --> 300
    bar [148.8, 189.2, 238.0]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 600
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 3: part 2, in-process median (ms, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, ms" 0 --> 20
    bar [7.64, 11.7, 12.4]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 600
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 3: whole process, hyperfine mean (ms, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, ms" 0 --> 20
    bar [10.4, 13.3, 14.5]
```

<!-- BENCH:END -->
