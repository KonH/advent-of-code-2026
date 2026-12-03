# Day 1: Dusty Shed

[Puzzle page](https://adventofcode.com/2026/day/1) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

The input is a list of integer container IDs, one per line, with many repeats.

* **Part 1** – find the three IDs that occur most often and multiply them.
* **Part 2** – find the three IDs that occur least often and multiply them.

## Approach

Build a frequency table `id → count` in one pass (O(n)), then rank the distinct IDs by count
(descending for part 1, ascending for part 2) and take the first three. Only the top three are needed,
so a partial sort is enough; with ~500 distinct IDs any ranking is cheap. Ties are broken by the smaller
ID so the result is deterministic (the real input has no ties at the boundary).

Both parts share one helper parameterised by the ordering direction.

## Implementation notes per language

| | C# (.NET, Native AOT) | C++23 | Go |
|---|---|---|---|
| Parse | `string.Split` + `int.Parse` via LINQ `Select` → `int[]` | hand-rolled scan with `std::from_chars` into `std::vector<int>` | `strings.Fields` + `strconv.Atoi` |
| Counting | LINQ `CountBy` (.NET 9+) | `std::unordered_map<int,int>` | `map[int]int` |
| Ranking | `OrderBy`/`OrderByDescending` + `ThenBy`, `Take(3)`, `Aggregate` | `std::ranges::partial_sort` with `std::greater<>` / `std::less<>` comparator template | `slices.SortedFunc(maps.Keys(...))` with `cmp.Or(cmp.Compare…)` |
| Tests | `--self-test` in the AOT binary | `--self-test` in the binary | `go test` (+ a `testing.B` benchmark) |

Differences: C# is the most declarative (a single LINQ pipeline per part), C++ avoids a full sort with
`partial_sort` and parses without allocations per number, Go is explicit and uses the generic
`slices`/`maps`/`cmp` packages; its comparator does map lookups, which dominates its in-process time.

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All three implementations produce identical answers on the real input (answers are not published
because the input is private).

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-03T08:36:22+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
Toolchains: .NET 10.0.404 (Native AOT), g++ (Debian 14.2.0-19) 14.2.0, go version go1.27.3 linux/amd64.

* **In-process**: the input file is read once, then parse / part 1 / part 2 are each timed separately
  over 1000 iterations with the language's monotonic clock; the **median** is reported.
* **Process**: `hyperfine 1.19.0` with `-N --warmup 5 --min-runs 30`, i.e. full program run
  (process start-up, runtime init, file read, parse, both parts, output).

| Language | Parse, µs | Part 1, µs | Part 2, µs | Parse+P1+P2, µs | Process mean ± σ, ms | Process min, ms |
|---|---:|---:|---:|---:|---:|---:|
| C# | 71.58 | 38.22 | 35.45 | 145.3 | 2.09 ± 0.24 | 1.56 |
| C++ | 8.10 | 18.65 | 18.32 | 45.06 | 1.15 ± 0.16 | 0.83 |
| Go | 27.13 | 131.3 | 130.5 | 288.9 | 1.65 ± 0.23 | 1.14 |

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
    title "Day 1: parse, in-process median (µs, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, µs" 0 --> 90
    bar [71.6, 8.1, 27.1]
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
    title "Day 1: part 1, in-process median (µs, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, µs" 0 --> 200
    bar [38.2, 18.6, 131.3]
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
    title "Day 1: part 2, in-process median (µs, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, µs" 0 --> 200
    bar [35.5, 18.3, 130.5]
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
    title "Day 1: whole process, hyperfine mean (ms, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, ms" 0 --> 3
    bar [2.09, 1.15, 1.65]
```

<!-- BENCH:END -->
