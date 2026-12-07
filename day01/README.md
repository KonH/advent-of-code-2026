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
choice is also why idiomatic Go is the slowest of the compiled implementations on this day: every comparison during the sort hashes into the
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

### Rust, Python and Haskell

**Rust, Python and Haskell** implement exactly the same algorithm. Rust is written with iterators, `enum`/`match` and
the standard collections, without `unsafe` or external crates; Python is plain, readable standard-library code (no
NumPy); Haskell is pure functional code with strict containers, and its benchmark harness forces every result with
`Control.DeepSeq.force` so laziness cannot skip work.

| | Rust | Python | Haskell |
|---|---|---|---|
| Parse | `split_ascii_whitespace` + `str::parse` → `Vec<i64>` | `text.split()` + `int` in a list comprehension | `map read . words` |
| Counting | `HashMap::entry(id).or_default()` | `collections.Counter` | `Data.Map.Strict.fromListWith (+)` |
| Ranking | pairs `Vec<(id, count)>` sorted with `sort_unstable_by_key` and `(Reverse(count), id)` | `sorted(counts, key=(±count, id))`, `math.prod` of the first three | `sortOn (Down count, id)`, `product . take 3` |
| Tests | `cargo test` (`#[cfg(test)]` module) | `unittest` (`test_solution.py`) | `--self-test` in the binary |

The Rust version sorts plain `(id, count)` pairs, so – unlike idiomatic Go – the comparator never touches the map.
Python's `Counter` is implemented in C, so counting is cheap and the run time is mostly the interpreter loop of the
list comprehension and the key function. Haskell's `read` on `String` (a linked list of characters) dominates its
parse time.

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All implementations (C# AOT, C# JIT, C++, Go, Go fast, Rust, Python, Haskell) produce identical answers on the real input (answers are not
published because the input is private).

**Benchmark summary** (details, charts and points below).

* In-process total (parse + part 1 + part 2): Go (fast) 25 µs (unscored), C++ 50 µs, Rust 96 µs, C# (JIT) 101 µs,
  C# (AOT) 142 µs, idiomatic Go 312 µs, Python 468 µs, **Haskell 1.83 ms**. Rust sorts plain `(id, count)` pairs and
  lands next to C#; Python's `Counter` and `sorted` run in C, so it is only 1.5× slower than idiomatic Go. Haskell
  spends 1.3 ms of its 1.8 ms in `read` over a `String` (a linked list of characters).
* Whole process: Rust 0.86 ms, C++ 1.2 ms, Go 1.8 ms, C# (AOT) 2.2 ms, Haskell 5.9 ms, Python 14 ms (interpreter
  start-up), **C# (JIT) 40 ms** (runtime start-up dominates a 0.1 ms workload).
* Peak memory: Rust 2.1 MB, Go 2.3 MB, C++ 3.7 MB, C# (AOT) 4.1 MB, Haskell 8.4 MB, Python 9.6 MB, **C# (JIT) 28 MB**.
* Points: speed – C++ +1 (best part 1, part 2 and total), Haskell −1; memory – Rust +1, C# (JIT) −1.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-07T07:58:43+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
Toolchains: .NET 10.0.404, g++ (Debian 14.2.0-19) 14.2.0, go version go1.27.3 linux/amd64, rustc 1.100.1 (20ddd0171 2026-11-25), Python 3.13.5 (CPython), GHC 9.10.3.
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
| C# (AOT) | 70.35 | 37.35 | 34.04 | 141.7 | 2.18 ± 0.58 | 1.55 | 4.1 |
| C# (JIT) | 51.16 | 27.08 | 22.46 | 100.7 | 40.22 ± 3.73 | 36.42 | 27.9 |
| C++ | 9.00 | 20.16 | 20.31 | 49.47 | 1.20 ± 0.16 | 0.83 | 3.7 |
| Go | 29.09 | 141.6 | 140.9 | 311.6 | 1.80 ± 0.25 | 1.24 | 2.3 |
| Rust | 13.55 | 41.29 | 41.25 | 96.09 | 0.86 ± 0.28 | 0.56 | 2.1 |
| Python | 105.0 | 181.9 | 181.6 | 468.4 | 14.33 ± 5.81 | 11.94 | 9.6 |
| Haskell | 1296.0 | 274.7 | 261.7 | 1832.5 | 5.94 ± 0.96 | 4.48 | 8.4 |
| Go (fast)* | 9.91 | 7.56 | 7.54 | 25.01 | 1.26 ± 0.21 | 0.89 | 2.1 |

\* Go (fast) is an extra optimised variant: shown on the charts and in the tables, but not scored and never coloured.

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1200
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 1: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 0.14", "C# (JIT) 0.1", "C++ 0.049", "Go 0.31", "Rust 0.096", "Python 0.47", "Haskell 1.83", "Go (fast)* 0.025"]
    y-axis "time, ms" 0 --> 3
    bar [0.14, 0.1, -3, 0.31, 0.096, 0.47, -3, 0.025]
    bar [-3, -3, 0.049, -3, -3, -3, -3, -3]
    bar [-3, -3, -3, -3, -3, -3, 1.83, -3]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1200
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 1: parse, in-process median (ms)"
    x-axis ["C# (AOT) 0.07", "C# (JIT) 0.051", "C++ 0.009", "Go 0.029", "Rust 0.014", "Python 0.1", "Haskell 1.3", "Go (fast)* 0.01"]
    y-axis "time, ms" 0 --> 2
    bar [0.07, 0.051, -2, 0.029, 0.014, 0.1, -2, 0.01]
    bar [-2, -2, 0.009, -2, -2, -2, -2, -2]
    bar [-2, -2, -2, -2, -2, -2, 1.3, -2]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1200
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 1: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 37.3", "C# (JIT) 27.1", "C++ 20.2", "Go 141.6", "Rust 41.3", "Python 181.9", "Haskell 274.7", "Go (fast)* 7.56"]
    y-axis "time, µs" 0 --> 400
    bar [37.3, 27.1, -400, 141.6, 41.3, 181.9, -400, 7.56]
    bar [-400, -400, 20.2, -400, -400, -400, -400, -400]
    bar [-400, -400, -400, -400, -400, -400, 274.7, -400]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1200
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 1: part 2, in-process median (µs)"
    x-axis ["C# (AOT) 34", "C# (JIT) 22.5", "C++ 20.3", "Go 140.9", "Rust 41.3", "Python 181.6", "Haskell 261.7", "Go (fast)* 7.54"]
    y-axis "time, µs" 0 --> 400
    bar [34.0, 22.5, -400, 140.9, 41.3, 181.6, -400, 7.54]
    bar [-400, -400, 20.3, -400, -400, -400, -400, -400]
    bar [-400, -400, -400, -400, -400, -400, 261.7, -400]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1200
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 1: whole process, mean (ms)"
    x-axis ["C# (AOT) 2.18", "C# (JIT) 40.2", "C++ 1.2", "Go 1.8", "Rust 0.86", "Python 14.3", "Haskell 5.94", "Go (fast)* 1.26"]
    y-axis "time, ms" 0 --> 50
    bar [2.18, -50, 1.2, 1.8, -50, 14.3, 5.94, 1.26]
    bar [-50, -50, -50, -50, 0.86, -50, -50, -50]
    bar [-50, 40.2, -50, -50, -50, -50, -50, -50]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1200
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 1: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 4.1", "C# (JIT) 27.9", "C++ 3.7", "Go 2.3", "Rust 2.1", "Python 9.6", "Haskell 8.4", "Go (fast)* 2.1"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [4.1, -40, 3.7, 2.3, -40, 9.6, 8.4, 2.1]
    bar [-40, -40, -40, -40, 2.1, -40, -40, -40]
    bar [-40, 27.9, -40, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 141.7 | 0 | 0 | 0 | **0** | 4.1 | **0** | **0** |
| C# (JIT) | 100.7 | 0 | 0 | 0 | **0** | 27.9 | **−1** | **−1** |
| C++ | 49.47 | +0.25 | +0.25 | +0.5 | **+1** | 3.7 | **0** | **+1** |
| Go | 311.6 | 0 | 0 | 0 | **0** | 2.3 | **0** | **0** |
| Rust | 96.09 | 0 | 0 | 0 | **0** | 2.1 | **+1** | **+1** |
| Python | 468.4 | 0 | 0 | 0 | **0** | 9.6 | **0** | **0** |
| Haskell | 1832.5 | −0.25 | −0.25 | −0.5 | **−1** | 8.4 | **0** | **−1** |
| Go (fast)* | 25.01 | – | – | – | **–** | 2.1 | **–** | **–** |

\* Go (fast) is an extra optimised variant: shown on the charts and in the tables, but not scored and never coloured.

<!-- BENCH:END -->
