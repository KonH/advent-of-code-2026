# Day 1: Dusty Shed

[Puzzle page](https://adventofcode.com/2026/day/1) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

The input is a list of integer container IDs, one per line (2 010 numbers on my input, about 500 different values),
so most IDs appear several times. The Elves are looking for things whose IDs are special because of how often they
occur in the list.

A tiny example, the list `57 57 55 57 76 78 57 45 43 78 43 76 43 78 57 45 57 76 43 43 76` (21 numbers):

| ID | 57 | 43 | 76 | 78 | 45 | 55 |
|---|--:|--:|--:|--:|--:|--:|
| occurrences | 6 | 5 | 4 | 3 | 2 | 1 |

* **Part 1** – take the three IDs that occur **most often** (57, 43, 76) and multiply them: 57 · 43 · 76 = 186 276.
* **Part 2** – take the three IDs that occur **least often** (55, 45, 78) and multiply them: 55 · 45 · 78 = 193 050.

## Approach

1. Read all numbers.
2. Count how many times every ID occurs (a table `id → count`, one pass over the list).
3. Rank the distinct IDs by their count: most frequent first for part 1, least frequent first for part 2.
4. Multiply the first three.

Both parts share one helper `TopThreeProduct(ids, direction)`; the only difference is the ranking direction.
Ties in the count are broken by the smaller ID so that the result is deterministic (my input has no tie at the
boundary of the top three, so this never changes the answer).

### Algorithm

```mermaid
flowchart LR
    IN(["input file"]) --> PARSE["<b>Parse</b><br/>read all integers<br/>→ list of IDs"]
    PARSE -->|"Part 1: most common first"| TOP
    PARSE -->|"Part 2: least common first"| TOP

    subgraph TOP ["TopThreeProduct(ids, direction)"]
        direction TB
        T1["count = empty table<br/>(id → number of occurrences)"] --> T2{"another id<br/>in the list?"}
        T2 -- yes --> T3["count[id] += 1"]
        T3 --> T2
        T2 -- no --> T4["rank distinct ids by count<br/>(direction decides asc / desc,<br/>ties: smaller id first)"]
        T4 --> T5["take the first three ids"]
        T5 --> T6(["return id1 × id2 × id3"])
    end

    TOP --> OUT(["answer of the part = returned product"])
```

### Worked example

For the 21-number list above the table is `57→6, 43→5, 76→4, 78→3, 45→2, 55→1`. Part 1 ranks it as
57, 43, 76, … and multiplies the first three; part 2 ranks it the other way: 55, 45, 78, … → 193 050.

### Why it is correct, and complexity

The counts fully determine the ranking, and the first three entries of a ranking are, by definition, the three most
(or least) common IDs. Counting is one pass, `O(n)`. Ranking `k` distinct IDs costs `O(k log k)` with a full sort,
`O(k)` with a 3-slot selection - negligible for `k ≈ 500` either way. The whole puzzle is dominated by parsing and
hash-table (or array) updates, which is why it runs in tens to hundreds of microseconds.

## Implementation notes per language

The idiomatic C#, C++ and Go solutions follow that outline. A fourth, performance-focused Go implementation lives in
`go-fast/` and is included in the tests, the agreement check, the tables and the charts, but **not in the scoring**.

| | C# (.NET 10) – AOT and JIT | C++23 | Go (idiomatic) | Go (fast) |
|---|---|---|---|---|
| Parse | `string.Split` + `int.Parse` via LINQ `Select` → `int[]` | hand-rolled scan with `std::from_chars` into `std::vector<int>` | `strings.Fields` + `strconv.Atoi` | byte-level scan of the input, accumulating each integer in place (no per-number strings) |
| Counting | LINQ `CountBy` | `std::unordered_map<int,int>` | `map[int]int` | a dense `[]int` over `[min, max]` when the span is at most 1e6 (the real IDs are 3-digit); map fallback otherwise |
| Ranking | `OrderBy`/`OrderByDescending` + `ThenBy`, `Take(3)`, `Aggregate` | `std::ranges::partial_sort` with `std::greater<>` / `std::less<>` | `slices.SortedFunc(maps.Keys(...))` with `cmp.Or(cmp.Compare…)` - the comparator looks up the map on every comparison | linear 3-slot selection over `(id, count)` pairs; no full sort, no map lookups in a comparator |
| Tests | `--self-test` in both C# binaries | `--self-test` in the binary | `go test` (+ a `testing.B` benchmark) | `go test` (examples + a wide-ID fallback case) |

**C# (AOT) vs C# (JIT)** use exactly the same sources. AOT is a self-contained Native AOT executable; JIT is the
ordinary framework-dependent Release build whose methods are compiled at run time. Differences: C# is the most
declarative (a single LINQ pipeline per part), C++ avoids a full sort with `partial_sort` and parses without a
string per number, and the idiomatic Go is explicit and uses the generic `slices`/`maps`/`cmp` packages. That last
choice is also why idiomatic Go is the slowest of the four on this day: every comparison during the sort hashes into the
count map.

### Why the extra Go variant is faster

The idiomatic Go solution is deliberately written in the same style as the other languages and is left unchanged.
`go-fast` keeps the same answers and the same CLI but tightens the hot path:

1. **Parsing** – walking the bytes and accumulating `v = v*10 + digit` avoids `strings.Fields` (which allocates a
   slice of substrings) and `strconv.Atoi`. This is the same idea as the C++ `from_chars` scan.
2. **Counting** – IDs are small non-negative integers, so a dense slice indexed by `id - min` turns each increment
   into a plain array store. A map is used only when the span is large or an ID is negative, and even then the map
   is spilled into a slice of pairs *before* ranking, so the comparator never does a hash lookup.
3. **Ranking** – only three values are needed, so a single pass that inserts into a 3-slot list is enough.

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All implementations (C# AOT, C# JIT, C++, Go, Go fast) produce identical answers on the real input (answers are not
published because the input is private).

**Benchmark summary** (details, charts and points below). In-process total (parse + part 1 + part 2): Go (fast)
23 µs (unscored), C++ 41 µs, C# (JIT) 88 µs, C# (AOT) 126 µs, idiomatic Go 284 µs. Whole process: C++ 1.1 ms,
Go 1.5 ms, C# (AOT) 1.9 ms, **C# (JIT) 36 ms** (runtime start-up dominates a 0.1 ms workload). Peak memory: Go 2.3 MB,
C++ 3.7 MB, C# (AOT) 4.2 MB, **C# (JIT) 28 MB**. Once warmed up, the JIT-compiled C# is actually faster than the AOT build
here, but it pays for that at start-up and in memory.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-04T08:41:18+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
Toolchains: .NET 10.0.404, g++ (Debian 14.2.0-19) 14.2.0, go version go1.27.3 linux/amd64.
C# is measured in two modes built from the same sources: **C# (AOT)** is a self-contained Native AOT executable
(`PublishAot`), **C# (JIT)** is the ordinary framework-dependent Release build executed by the .NET runtime
(tiered JIT, dynamic PGO and other defaults, no ReadyToRun).

* **In-process**: the input file is read once, then parse / part 1 / part 2 are each timed separately
  over 1000 iterations with the language's monotonic clock; the **median** is reported.
  The C# harness first runs the workload for 600 ms so that the tiered JIT has promoted the hot methods to
  optimised code; C# (JIT) is therefore measured at its warmed-up steady state, and the cost of JIT warm-up
  shows up only in the whole-process numbers.
* **Process**: `hyperfine 1.19.0` with `-N --warmup 5 --min-runs 30`, i.e. full program run
  (process start-up, runtime init, file read, parse, both parts, output).
* **Peak memory**: maximum resident set size (RSS) of the whole process, the median of the runs recorded in
  `results.json` (`scripts/peakmem.py`; each run is a fresh process on the real input, measured with
  `wait4`/`ru_maxrss`). It includes runtime, code pages, stacks and heap, so the managed runtime dominates for tiny inputs.

| Implementation | Parse, µs | Part 1, µs | Part 2, µs | Parse+P1+P2, µs | Process mean ± σ, ms | Process min, ms | Peak RSS, MB |
|---|---:|---:|---:|---:|---:|---:|---:|
| C# (AOT) | 62.74 | 32.80 | 30.10 | 125.6 | 1.88 ± 0.38 | 1.41 | 4.2 |
| C# (JIT) | 45.65 | 23.11 | 19.48 | 88.24 | 36.00 ± 6.08 | 31.84 | 28.0 |
| C++ | 6.60 | 17.36 | 17.49 | 41.44 | 1.09 ± 0.20 | 0.80 | 3.7 |
| Go | 26.71 | 129.0 | 128.6 | 284.3 | 1.54 ± 0.21 | 1.14 | 2.3 |
| Go (fast)* | 8.95 | 7.04 | 7.28 | 23.27 | 1.13 ± 0.27 | 0.82 | 2.2 |

\* Go (fast) is an extra optimised variant: shown on the charts and in the tables, but not scored and never coloured.

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the four scored
implementations); everything else is blue. Lower is better everywhere.

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 850
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 1: speed (scored), parse+P1+P2 median (µs)"
    x-axis ["C# (AOT) 125.6", "C# (JIT) 88.2", "C++ 41.4", "Go 284.3", "Go (fast)* 23.3"]
    y-axis "time, µs" 0 --> 400
    bar [125.6, 88.2, -400, -400, 23.3]
    bar [-400, -400, 41.4, -400, -400]
    bar [-400, -400, -400, 284.3, -400]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 850
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 1: parse, in-process median (µs)"
    x-axis ["C# (AOT) 62.7", "C# (JIT) 45.7", "C++ 6.6", "Go 26.7", "Go (fast)* 8.95"]
    y-axis "time, µs" 0 --> 80
    bar [-80, 45.7, -80, 26.7, 8.95]
    bar [-80, -80, 6.6, -80, -80]
    bar [62.7, -80, -80, -80, -80]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 850
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 1: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 32.8", "C# (JIT) 23.1", "C++ 17.4", "Go 129", "Go (fast)* 7.04"]
    y-axis "time, µs" 0 --> 200
    bar [32.8, 23.1, -200, -200, 7.04]
    bar [-200, -200, 17.4, -200, -200]
    bar [-200, -200, -200, 129.0, -200]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 850
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 1: part 2, in-process median (µs)"
    x-axis ["C# (AOT) 30.1", "C# (JIT) 19.5", "C++ 17.5", "Go 128.6", "Go (fast)* 7.28"]
    y-axis "time, µs" 0 --> 200
    bar [30.1, 19.5, -200, -200, 7.28]
    bar [-200, -200, 17.5, -200, -200]
    bar [-200, -200, -200, 128.6, -200]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 850
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 1: whole process, mean (ms)"
    x-axis ["C# (AOT) 1.88", "C# (JIT) 36", "C++ 1.09", "Go 1.54", "Go (fast)* 1.13"]
    y-axis "time, ms" 0 --> 50
    bar [1.88, -50, -50, 1.54, 1.13]
    bar [-50, -50, 1.09, -50, -50]
    bar [-50, 36.0, -50, -50, -50]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 850
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 1: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 4.2", "C# (JIT) 28", "C++ 3.7", "Go 2.3", "Go (fast)* 2.2"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [4.2, -40, 3.7, -40, 2.2]
    bar [-40, -40, -40, 2.3, -40]
    bar [-40, 28.0, -40, -40, -40]
```

### Points

Two separate categories, decided only among the four main implementations (C# AOT, C# JIT, C++, Go): **Speed**
(in-process parse + part 1 + part 2, median) and **Memory** (peak RSS of the whole process). Best 🟩 +1, worst 🟥 −1,
the rest 0; ties are judged on the displayed value (speed to 3 significant digits, memory to 0.1 MB) and tied
winners/losers split the point. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Speed (parse+P1+P2), µs | Speed pts | Peak RSS, MB | Memory pts | Day total |
|---|---:|:---:|---:|:---:|:---:|
| C# (AOT) | 125.6 | 0 | 4.2 | 0 | 0 |
| C# (JIT) | 88.24 | 0 | 28.0 | −1 | −1 |
| C++ | 41.44 | +1 | 3.7 | 0 | +1 |
| Go | 284.3 | −1 | 2.3 | +1 | 0 |
| Go (fast)* | 23.27 | – | 2.2 | – | – |

\* Go (fast) is an extra optimised variant: shown on the charts and in the tables, but not scored and never coloured.

<!-- BENCH:END -->
