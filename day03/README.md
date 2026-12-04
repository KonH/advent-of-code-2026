# Day 3: Foggy Forest

[Puzzle page](https://adventofcode.com/2026/day/3) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

The input is a map of a forest: a 141 × 141 grid where `#` is a tree and `.` is empty ground (1 560 trees). The Elves
suspect a forest is artificial if trees form perfect squares, so the task is to **count squares whose four corners
are all trees**.

A tiny example (the map has one square, 5 trees in the shape of the corners):

```
#...#
.....
.....
.....
#...#
```

* **Part 1** – count only squares whose sides are parallel to the grid. Another example:

  ```
  #.#.#
  .....
  #.#.#
  .....
  #.#.#
  ```

  has 5: four small squares (side 2) and one big one (side 4).
* **Part 2** – count squares at **any rotation**, as long as the corners are grid points with trees. Example (one square, tilted):

  ```
  .#...
  ....#
  .....
  #....
  ...#.
  ```

## Approach

Describe a square by one corner `p` and the edge vector `v = (dx, dy)` (columns, rows) leaving it; the other corners
are `p + v`, `p + v + rot(v)` and `p + rot(v)`, where `rot(dx, dy) = (−dy, dx)` is the vector turned by 90°. A square has
four edge vectors (`v` and its three rotations), lying in four different quadrants, so exactly one of them has
`dx ≥ 1, dy ≥ 0`. If we only enumerate those vectors, every square is counted **once**:

* **Part 1** = vectors `(s, 0)` only (grid-aligned squares), `s = 1…`.
* **Part 2** = all vectors with `dx ≥ 1, dy ≥ 0` that fit into the map (`dx + dy` is the number of rows and columns
  the square spans, so `dx + dy ≤ 140`; about 10 000 vectors).

For a fixed vector, instead of testing each tree separately, test **all columns at once**. Store every map row as a
bit set (bit `c` = tree in column `c`). For base row `r`, the four corners are in rows `r`, `r+dy`, `r+dx+dy`, `r+dx`,
at column offsets `0`, `+dx`, `+dx−dy`, `−dy`. Shift each row by its offset so that the four corners line up in the
same bit, `AND` the four rows, and the popcount of the result is the number of squares with this vector and this
base row. Summing over rows and vectors gives the answer.

### Algorithm

```mermaid
flowchart LR
    IN(["input file"]) --> PARSE["<b>Parse</b><br/>each map row → bit set<br/>(bit c = tree in column c)"]

    PARSE --> A1["<b>Part 1</b><br/>total = 0"]
    A1 --> A2{"another side s<br/>(1 … size−1)?"}
    A2 -- yes --> A3["total += Count(dx = s, dy = 0)"]
    A3 --> A2
    A2 -- no --> A4(["Part 1 answer = total"])

    PARSE --> B1["<b>Part 2</b><br/>total = 0"]
    B1 --> B2{"another vector (dx, dy)<br/>with dx ≥ 1, dy ≥ 0,<br/>dx + dy ≤ size−1?"}
    B2 -- yes --> B3["total += Count(dx, dy)"]
    B3 --> B2
    B2 -- no --> B4(["Part 2 answer = total"])

    A3 -.-> C
    B3 -.-> C
    subgraph C ["Count(dx, dy): squares with edge vector (dx, dy)"]
        direction TB
        C1["n = 0, base row r = 0"] --> C2{"r + dx + dy<br/>inside the map?"}
        C2 -- no --> C3(["return n"])
        C2 -- yes --> C4["row A = row r<br/>row B = row r+dy, shifted by dx<br/>row C = row r+dx+dy, shifted by dx−dy<br/>row D = row r+dx, shifted by −dy"]
        C4 --> C5["n += popcount(A AND B AND C AND D)"]
        C5 --> C6["r = r + 1"]
        C6 --> C2
    end
```

### Worked example (part 2)

Map `.#... / ....# / ..... / #.... / ...#.`: trees at (column, row) = (1,0), (4,1), (0,3), (3,4). Take the vector
`(dx, dy) = (3, 1)` and base row 0. The four rows are 0, 1, 4 and 3:

* row 0 has a tree in column 1;
* row 1 shifted by `dx = 3`: its tree in column 4 lands in column 1;
* row 4 shifted by `dx − dy = 2`: its tree in column 3 lands in column 1;
* row 3 shifted by `−dy = −1`: its tree in column 0 lands in column 1.

Column 1 is set in all four rows, so the AND has one bit: one square with corners (1,0), (4,1), (3,4), (0,3). No other
vector and base row finds anything on this map, so the answer is 1, as in the statement.

### Why it is correct, and complexity

Each square is counted exactly once because it has exactly one edge vector with `dx ≥ 1, dy ≥ 0`, and with the vector
fixed its starting corner `p` is determined. The shift-and-AND test is simply "tree at `p`, at `p+v`, at `p+v+rot(v)`
and at `p+rot(v)`" evaluated for 64 columns per machine word. Cost: about 10 000 vectors × ~140 base rows × 3 words
≈ 4 million word operations for part 2, instead of looking at every pair of the 1 560 trees (about 1.2 million pairs,
each needing further lookups). The answer was cross-checked against a brute force (all tree pairs as edges) on the real
input and on random maps in the Go tests.

## Implementation notes per language

| | C# (.NET 10) – AOT and JIT | C++23 | Go |
|---|---|---|---|
| Row representation | `ulong[]` per row inside a `record Forest` | `std::bitset<192>` per row | `[]uint64` per row |
| Shifts | `Window(row, w, k)` computes only the needed 64-bit word of a shifted row (local static helper, `ReadOnlySpan<ulong>`) | whole-bitset `operator>>` / `operator<<` | `window(row, w, k)` like C# |
| Popcount | `BitOperations.PopCount` (hardware `popcnt`) | `std::bitset::count()` | `math/bits.OnesCount64` |
| Part 1 | LINQ `Enumerable.Range(...).Sum(...)` over side lengths | plain loop | plain loop |
| Tests | `--self-test` with all statement examples in both C# binaries | `--self-test` | `go test`: examples + random maps vs. brute force for both parts |

C# and Go compute each shifted word on demand (no temporary bit sets), while the idiomatic C++ version uses
`std::bitset` value semantics: every `>>`/`<<` creates a new 3-word bit set with a generic shift loop. That is the most
readable code but costs more per operation, which is why C++ is *not* the fastest here. A hand-rolled word window (as in C#/Go) would remove
that overhead in C++. C++ is compiled with `-march=x86-64-v2` so that, like Native AOT (x86-64-v2 baseline) and Go
(runtime CPU detection), it uses the hardware `popcnt` instruction.

**C# (AOT) vs C# (JIT)**: the same code; this day shows that the two are not equivalent in speed. The JIT build,
once warmed up, beats the AOT build in-process (total ≈5.8 ms vs ≈7.9 ms) - probably because the JIT
targets the actual CPU and uses profile-guided optimisation, whereas Native AOT targets the generic x86-64-v2
baseline. But with a single cold run (whole process) the JIT build needs 62 ms against 9.6 ms for AOT, because the
hot loops start in slow unoptimised code and the runtime has to be started and the methods compiled.

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All implementations (C# AOT, C# JIT, C++, Go) produce identical answers on the real input (answers are not published
because the input is private).

**Benchmark summary** (details, charts and points below). In-process total (parse + part 1 + part 2): C# (JIT) 5.8 ms,
C# (AOT) 7.9 ms, C++ 11.7 ms and Go 11.7 ms (a tie at three significant digits). Whole process: C# (AOT) 9.6 ms, C++ 12.9 ms,
Go 15.3 ms, **C# (JIT) 62 ms**. Peak memory: Go 2.1 MB, C++ 3.7 MB, C# (AOT) 3.9 MB, **C# (JIT) 28 MB**.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-04T08:42:29+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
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
| C# (AOT) | 76.59 | 144.7 | 7678.9 | 7900.2 | 9.58 ± 1.14 | 8.71 | 3.9 |
| C# (JIT) | 60.10 | 111.0 | 5640.1 | 5811.2 | 62.33 ± 1.66 | 58.95 | 28.0 |
| C++ | 36.46 | 188.1 | 11489.4 | 11713.9 | 12.93 ± 1.27 | 11.66 | 3.7 |
| Go | 52.12 | 217.1 | 11447.7 | 11716.9 | 15.31 ± 2.19 | 12.96 | 2.1 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the four scored
implementations); everything else is blue. Lower is better everywhere.

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 680
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 3: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 7.9", "C# (JIT) 5.81", "C++ 11.7", "Go 11.7"]
    y-axis "time, ms" 0 --> 20
    bar [7.9, -20, -20, -20]
    bar [-20, 5.81, -20, -20]
    bar [-20, -20, 11.7, 11.7]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 680
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 3: parse, in-process median (µs)"
    x-axis ["C# (AOT) 76.6", "C# (JIT) 60.1", "C++ 36.5", "Go 52.1"]
    y-axis "time, µs" 0 --> 90
    bar [-90, 60.1, -90, 52.1]
    bar [-90, -90, 36.5, -90]
    bar [76.6, -90, -90, -90]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 680
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 3: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 144.7", "C# (JIT) 111", "C++ 188.1", "Go 217.1"]
    y-axis "time, µs" 0 --> 300
    bar [144.7, -300, 188.1, -300]
    bar [-300, 111.0, -300, -300]
    bar [-300, -300, -300, 217.1]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 680
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 3: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 7.68", "C# (JIT) 5.64", "C++ 11.5", "Go 11.4"]
    y-axis "time, ms" 0 --> 20
    bar [7.68, -20, -20, 11.4]
    bar [-20, 5.64, -20, -20]
    bar [-20, -20, 11.5, -20]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 680
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 3: whole process, mean (ms)"
    x-axis ["C# (AOT) 9.58", "C# (JIT) 62.3", "C++ 12.9", "Go 15.3"]
    y-axis "time, ms" 0 --> 80
    bar [-80, -80, 12.9, 15.3]
    bar [9.58, -80, -80, -80]
    bar [-80, 62.3, -80, -80]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 680
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 3: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.9", "C# (JIT) 28", "C++ 3.7", "Go 2.1"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [3.9, -40, 3.7, -40]
    bar [-40, -40, -40, 2.1]
    bar [-40, 28.0, -40, -40]
```

### Points

Two separate categories, decided only among the four main implementations (C# AOT, C# JIT, C++, Go): **Speed**
(in-process parse + part 1 + part 2, median) and **Memory** (peak RSS of the whole process). Best 🟩 +1, worst 🟥 −1,
the rest 0; ties are judged on the displayed value (speed to 3 significant digits, memory to 0.1 MB) and tied
winners/losers split the point. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Speed (parse+P1+P2), µs | Speed pts | Peak RSS, MB | Memory pts | Day total |
|---|---:|:---:|---:|:---:|:---:|
| C# (AOT) | 7900.2 | 0 | 3.9 | 0 | 0 |
| C# (JIT) | 5811.2 | +1 | 28.0 | −1 | 0 |
| C++ | 11713.9 | −0.5 | 3.7 | 0 | −0.5 |
| Go | 11716.9 | −0.5 | 2.1 | +1 | +0.5 |

<!-- BENCH:END -->
