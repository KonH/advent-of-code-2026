# Day 1: Dusty Shed

[Puzzle page](https://adventofcode.com/2026/day/1) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

The input is a list of integer container IDs, one per line, with many repeats.

* **Part 1** – find the three IDs that occur most often and multiply them.
* **Part 2** – find the three IDs that occur least often and multiply them.

## Approach

Build a frequency table `id → count` in one pass (O(n)), then rank the distinct IDs by count
(descending for part 1, ascending for part 2) and take the first three. Only the top three are needed,
so a partial sort / a 3-slot selection is enough; with ~500 distinct IDs any ranking is cheap. Ties are
broken by the smaller ID so the result is deterministic (the real input has no ties at the boundary).

Both parts share one helper parameterised by the ordering direction.

The idiomatic C#, C++ and Go solutions all follow that outline. A fourth, performance-focused Go
implementation lives in `go-fast/` and is included in the tests, the agreement check and the
benchmarks; it is described below.

## Implementation notes per language

| | C# (.NET, Native AOT) | C++23 | Go (idiomatic) | Go (fast) |
|---|---|---|---|---|
| Parse | `string.Split` + `int.Parse` via LINQ `Select` → `int[]` | hand-rolled scan with `std::from_chars` into `std::vector<int>` | `strings.Fields` + `strconv.Atoi` | byte-level scan of the input, accumulating each integer in place (no per-number strings) |
| Counting | LINQ `CountBy` | `std::unordered_map<int,int>` | `map[int]int` | a dense `[]int` over `[min, max]` when the span is at most 1e6 (the real IDs are 3-digit); map fallback otherwise |
| Ranking | `OrderBy`/`OrderByDescending` + `ThenBy`, `Take(3)`, `Aggregate` | `std::ranges::partial_sort` with `std::greater<>` / `std::less<>` | `slices.SortedFunc(maps.Keys(...))` with `cmp.Or(cmp.Compare…)` — the comparator looks up the map on every comparison | linear 3-slot selection over `(id, count)` pairs; no full sort, no map lookups in a comparator |
| Tests | `--self-test` in the AOT binary | `--self-test` in the binary | `go test` (+ a `testing.B` benchmark) | `go test` (examples + a wide-ID fallback case) |

Differences: C# is the most declarative (a single LINQ pipeline per part), C++ avoids a full sort with
`partial_sort` and parses without allocations per number, and the idiomatic Go is explicit and uses the
generic `slices`/`maps`/`cmp` packages. That last choice is also why idiomatic Go is the slowest of
the three on this day: every comparison during the sort hashes into the count map.

### Why the extra Go variant is faster

The idiomatic Go solution is deliberately written in the same style as the other two languages, and
is left unchanged. `go-fast` keeps the same answers and the same CLI, but tightens the hot path:

1. **Parsing** – walking the bytes and accumulating `v = v*10 + digit` avoids `strings.Fields`
   (which allocates a slice of substrings) and `strconv.Atoi`. This is the same idea as the C++
   `from_chars` scan.
2. **Counting** – IDs in this puzzle are small non-negative integers (the real input spans a few
   hundred values). A dense slice indexed by `id - min` turns each increment into a plain array
   store. A map is used only when the span is large or an ID is negative, and even then the map is
   spilled into a slice of pairs *before* ranking, so the comparator never does a hash lookup.
3. **Ranking** – only three values are needed, so a single pass that inserts into a 3-slot list is
   enough. No full sort of the ~500 distinct IDs, and no `maps.Keys` iterator allocation.

The contract of `Parse` / `Part1` / `Part2` is unchanged (parts recount independently, like the other
implementations), so the in-process phase timings stay comparable.

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All four implementations produce identical answers on the real input (answers are not published
because the input is private).

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-03T10:58:36+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
Toolchains: .NET 10.0.404 (Native AOT), g++ (Debian 14.2.0-19) 14.2.0, go version go1.27.3 linux/amd64.

* **In-process**: the input file is read once, then parse / part 1 / part 2 are each timed separately
  over 1000 iterations with the language's monotonic clock; the **median** is reported.
* **Process**: `hyperfine 1.19.0` with `-N --warmup 5 --min-runs 30`, i.e. full program run
  (process start-up, runtime init, file read, parse, both parts, output).

| Implementation | Parse, µs | Part 1, µs | Part 2, µs | Parse+P1+P2, µs | Process mean ± σ, ms | Process min, ms |
|---|---:|---:|---:|---:|---:|---:|
| C# | 67.18 | 37.32 | 34.30 | 138.8 | 2.05 ± 0.33 | 1.49 |
| C++ | 8.10 | 17.56 | 17.66 | 43.32 | 1.14 ± 0.28 | 0.83 |
| Go | 26.34 | 127.2 | 126.6 | 280.1 | 1.67 ± 0.29 | 1.13 |
| Go (fast) | 10.46 | 8.20 | 7.74 | 26.39 | 1.14 ± 0.21 | 0.79 |

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 640
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 1: parse, in-process median (µs, lower is better)"
    x-axis ["C#", "C++", "Go", "Go (fast)"]
    y-axis "time, µs" 0 --> 80
    bar [67.2, 8.1, 26.3, 10.5]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 640
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 1: part 1, in-process median (µs, lower is better)"
    x-axis ["C#", "C++", "Go", "Go (fast)"]
    y-axis "time, µs" 0 --> 200
    bar [37.3, 17.6, 127.2, 8.2]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 640
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 1: part 2, in-process median (µs, lower is better)"
    x-axis ["C#", "C++", "Go", "Go (fast)"]
    y-axis "time, µs" 0 --> 200
    bar [34.3, 17.7, 126.6, 7.74]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 640
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 1: whole process, hyperfine mean (ms, lower is better)"
    x-axis ["C#", "C++", "Go", "Go (fast)"]
    y-axis "time, ms" 0 --> 3
    bar [2.05, 1.14, 1.67, 1.14]
```

<!-- BENCH:END -->
