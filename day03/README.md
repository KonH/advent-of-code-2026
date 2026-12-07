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
once warmed up, beats the AOT build in-process (total ≈6.7 ms vs ≈8.6 ms) - probably because the JIT
targets the actual CPU and uses profile-guided optimisation, whereas Native AOT targets the generic x86-64-v2
baseline. But with a single cold run (whole process) the JIT build needs 82 ms against 11.1 ms for AOT, because the
hot loops start in slow unoptimised code and the runtime has to be started and the methods compiled.

### Rust, Python and Haskell

**Rust, Python and Haskell** implement exactly the same algorithm. Rust is written with iterators, `enum`/`match` and
the standard collections, without `unsafe` or external crates; Python is plain, readable standard-library code (no
NumPy); Haskell is pure functional code with strict containers, and its benchmark harness forces every result with
`Control.DeepSeq.force` so laziness cannot skip work.

| | Rust | Python | Haskell |
|---|---|---|---|
| Row bit set | `Vec<u64>` words per row (same layout as C++/Go) | **one arbitrary-precision `int` per row** | one `Integer` per row in a `Data.Array` |
| Shifting a row by k columns | `window()` assembles a 64-bit word from two neighbours with `div_euclid`/`rem_euclid` | `>>` / `<<` on the whole row (`_shift` handles negative k) | `shiftR` / `shiftL` / `shift` on the whole `Integer` |
| Counting | `u64::count_ones` per word, iterator `sum` | `int.bit_count()` inside a generator `sum` | `popCount`, strict `foldl'` |
| Tests | `cargo test` | `unittest` | `--self-test` |

Python and Haskell use the language's big integers as whole-row bit sets, which keeps the code very short: the
"four shifted rows ANDed together" step is literally one expression. Each shift allocates a new big integer, though,
so these two do much more allocation than the word-by-word Rust/C++/Go loops.

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All implementations (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell) produce identical answers on the real input (answers are not published
because the input is private).

**Benchmark summary** (details, charts and points below).

* In-process total (parse + part 1 + part 2): C# (JIT) 6.7 ms, Rust 7.7 ms, C# (AOT) 8.6 ms, C++ 12.5 ms, Go 13.0 ms,
  Haskell 35 ms, **Python 118 ms**. Part 2 (all square shapes) is ≈ 97 % of the time everywhere. Python and Haskell
  use whole-row big integers: very short code, but every shift allocates a new number.
* Whole process: Rust 9.5 ms, C# (AOT) 11.1 ms, C++ 13.9 ms, Go 15.9 ms, Haskell 42 ms, C# (JIT) 82 ms, **Python 168 ms**.
* Peak memory: Rust 2.0 MB, Go 2.1 MB, C++ 3.7 MB, C# (AOT) 3.9 MB, Haskell 9.0 MB, Python 12.0 MB, **C# (JIT) 28 MB**.
* Points: speed – C# (JIT) +1, Python −1; memory – Rust +1, C# (JIT) −1. (Python ran 81 and Haskell 274 in-process
  iterations within the 10 s budget.)

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-07T08:01:22+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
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
| C# (AOT) | 75.40 | 159.1 | 8332.8 | 8567.3 | 11.10 ± 1.69 | 9.45 | 3.9 |
| C# (JIT) | 64.89 | 144.9 | 6470.4 | 6680.2 | 81.99 ± 10.13 | 66.20 | 27.9 |
| C++ | 41.00 | 196.0 | 12222.2 | 12459.2 | 13.93 ± 1.01 | 12.55 | 3.7 |
| Go | 59.27 | 242.7 | 12677.6 | 12979.6 | 15.87 ± 2.14 | 13.89 | 2.1 |
| Rust | 27.92 | 148.3 | 7553.0 | 7729.2 | 9.46 ± 2.09 | 7.65 | 2.0 |
| Python | 517.7 | 2260.7 | 115371.8 | 118150.2 | 168.08 ± 22.71 | 146.82 | 12.0 |
| Haskell | 936.8 | 680.5 | 33675.9 | 35293.2 | 42.19 ± 3.11 | 38.52 | 9.0 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1050
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 3: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 8.57", "C# (JIT) 6.68", "C++ 12.5", "Go 13", "Rust 7.73", "Python 118.2", "Haskell 35.3"]
    y-axis "time, ms" 0 --> 200
    bar [8.57, -200, 12.5, 13.0, 7.73, -200, 35.3]
    bar [-200, 6.68, -200, -200, -200, -200, -200]
    bar [-200, -200, -200, -200, -200, 118.2, -200]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1050
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 3: parse, in-process median (µs)"
    x-axis ["C# (AOT) 75.4", "C# (JIT) 64.9", "C++ 41", "Go 59.3", "Rust 27.9", "Python 517.7", "Haskell 936.8"]
    y-axis "time, µs" 0 --> 2000
    bar [75.4, 64.9, 41.0, 59.3, -2000, 517.7, -2000]
    bar [-2000, -2000, -2000, -2000, 27.9, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, -2000, 936.8]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1050
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 3: part 1, in-process median (ms)"
    x-axis ["C# (AOT) 0.16", "C# (JIT) 0.14", "C++ 0.2", "Go 0.24", "Rust 0.15", "Python 2.26", "Haskell 0.68"]
    y-axis "time, ms" 0 --> 3
    bar [0.16, -3, 0.2, 0.24, 0.15, -3, 0.68]
    bar [-3, 0.14, -3, -3, -3, -3, -3]
    bar [-3, -3, -3, -3, -3, 2.26, -3]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1050
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 3: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 8.33", "C# (JIT) 6.47", "C++ 12.2", "Go 12.7", "Rust 7.55", "Python 115.4", "Haskell 33.7"]
    y-axis "time, ms" 0 --> 200
    bar [8.33, -200, 12.2, 12.7, 7.55, -200, 33.7]
    bar [-200, 6.47, -200, -200, -200, -200, -200]
    bar [-200, -200, -200, -200, -200, 115.4, -200]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1050
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 3: whole process, mean (ms)"
    x-axis ["C# (AOT) 11.1", "C# (JIT) 82", "C++ 13.9", "Go 15.9", "Rust 9.46", "Python 168.1", "Haskell 42.2"]
    y-axis "time, ms" 0 --> 200
    bar [11.1, 82.0, 13.9, 15.9, -200, -200, 42.2]
    bar [-200, -200, -200, -200, 9.46, -200, -200]
    bar [-200, -200, -200, -200, -200, 168.1, -200]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1050
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 3: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.9", "C# (JIT) 27.9", "C++ 3.7", "Go 2.1", "Rust 2", "Python 12", "Haskell 9"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [3.9, -40, 3.7, 2.1, -40, 12.0, 9.0]
    bar [-40, -40, -40, -40, 2.0, -40, -40]
    bar [-40, 27.9, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 8567.3 | 0 | 0 | 0 | **0** | 3.9 | **0** | **0** |
| C# (JIT) | 6680.2 | +0.25 | +0.25 | +0.5 | **+1** | 27.9 | **−1** | **0** |
| C++ | 12459.2 | 0 | 0 | 0 | **0** | 3.7 | **0** | **0** |
| Go | 12979.6 | 0 | 0 | 0 | **0** | 2.1 | **0** | **0** |
| Rust | 7729.2 | 0 | 0 | 0 | **0** | 2.0 | **+1** | **+1** |
| Python | 118150.2 | −0.25 | −0.25 | −0.5 | **−1** | 12.0 | **0** | **−1** |
| Haskell | 35293.2 | 0 | 0 | 0 | **0** | 9.0 | **0** | **0** |

<!-- BENCH:END -->
