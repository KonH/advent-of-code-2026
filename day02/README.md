# Day 2: Fulminating Farmland

[Puzzle page](https://adventofcode.com/2026/day/2) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

A track has waypoints in an endlessly repeating cycle of six colors: `r o y g b v r o y g b v …` (red, orange, yellow,
green, blue, violet). A robot starts on a red waypoint. Its program is a string of color letters (906 letters on my
input). To execute a letter, the robot walks forward to the **next** waypoint of that color; the distance is 1 to 6
(if it is already standing on that color it must go a full lap, 6).

A tiny example, program `obbvb` (positions in the cycle: r=0 o=1 y=2 g=3 b=4 v=5):

| instruction | from → to | distance |
|---|---|--:|
| `o` | r(0) → o(1) | 1 |
| `b` | o(1) → b(4) | 3 |
| `b` | b(4) → b (next lap) | 6 |
| `v` | b(4) → v(5) | 1 |
| `b` | v(5) → b(4), wrapping around | 5 |

Total = 16.

* **Part 1** – the total distance when the program runs as written.
* **Part 2** – the instructions may be rearranged. At every move the robot should be given the remaining
  instruction that moves it the farthest (standing on `o`, the best is `o` with 6, then `r` with 5, …). Rearrange
  the program like that and report the total distance. Example: `rybryb` becomes `rrbbyy`, distance 6+6+4+6+4+6 = 32.

## Approach

Map letters to numbers 0…5 (`roygbv`). Moving from color `p` to color `c` costs `(c − p) mod 6`, with 0 replaced by 6.

* **Part 1** is a single pass: add the cost of each instruction and remember the color the robot now stands on.
* **Part 2**: only *how many* instructions of each color exist matters, not their original order. Standing on color
  `p`, the farthest possible instruction is `p` itself (6), so as long as any `p` is left it is used - the robot
  just stays on `p` and every remaining `p` adds 6 (`6 · count[p]`). When `p` is used up, the next-best choices are
  the colors *just behind* `p` in the cycle: `p−1` costs 5, `p−2` costs 4, and so on. The robot takes the first
  color in that order that still has instructions, moves there, and the process repeats. Each color is used up
  exactly once, so there is no need to simulate the individual steps.

### Algorithm

```mermaid
flowchart LR
    IN(["input file"]) --> PARSE["<b>Parse</b><br/>letters r,o,y,g,b,v → 0..5<br/>→ program"]

    PARSE --> A1["<b>Part 1</b><br/>pos = 0 (red), total = 0"]
    A1 --> A2{"another<br/>instruction c?"}
    A2 -- yes --> A3["total += Step(pos, c)<br/>pos = c"]
    A3 --> A2
    A2 -- no --> A4(["Part 1 answer = total"])

    PARSE --> B1["<b>Part 2</b><br/>count[c] = how many of each color<br/>pos = 0 (red), total = 0"]
    B1 --> B2["total += 6 × count[pos]<br/>count[pos] = 0"]
    B2 --> B3["look at pos−1, pos−2, … pos−5 (mod 6):<br/>first color c with count[c] > 0"]
    B3 --> B4{"found c?"}
    B4 -- no --> B7(["Part 2 answer = total"])
    B4 -- yes --> B5["total += Step(pos, c)<br/>count[c] −= 1, pos = c"]
    B5 --> B2

    A3 -.-> S
    B5 -.-> S
    subgraph S ["Step(from, to)"]
        direction TB
        S1["d = (to − from) mod 6"] --> S2{"d = 0?"}
        S2 -- yes --> S3(["return 6"])
        S2 -- no --> S4(["return d"])
    end
```

### Worked example (part 2)

Program `rybryb`: counts r=2, y=2, b=2, robot on red.
1. On red: use both `r`: +12. No `r` left.
2. Colors behind red: `v` (none), `b` (2 left) → move to blue, cost 4; one `b` is consumed.
3. On blue: the remaining `b`: +6. Then behind blue: `g` (none), `y` → move to yellow, cost 4, one `y` consumed.
4. On yellow: the remaining `y`: +6. Nothing left.

Total 12 + 4 + 6 + 4 + 6 = 32, the same as the statement's `rrbbyy`.

### Why it is correct, and complexity

Part 1 follows the definition. Part 2 simply executes the rule the puzzle prescribes ("always take the instruction that
moves the farthest"), but in batches: while a color is available under the robot it is always the farthest choice, so
taking all of them in a row is the same as taking them one by one; and ordering the other colors by distance
`(c − p) mod 6` is exactly "nearest behind first". Parsing and counting are `O(n)`; the greedy loop runs at most 6
rounds with at most 5 lookups each, so it is constant time after the count. The program has under a thousand
letters, so everything finishes in microseconds - the timings below mostly measure parsing and language runtimes.

## Implementation notes per language

| | C# (.NET 10) – AOT and JIT | C++23 | Go |
|---|---|---|---|
| Parse | LINQ `Select` with `string.IndexOf` and a pattern (`is var i and >= 0`) that throws on bad input | `constexpr` 256-entry lookup table built by an immediately invoked lambda | `strings.IndexRune` over the runes |
| Step distance | private static `Step` | `constexpr step` with a `static_assert` check | small `step` function |
| Part 2 counts | `Span<long>` on the stack (`stackalloc`) | `std::array`, `std::exchange` to drain, `std::optional<int>` for "next color" | fixed-size array `[len(palette)]int64`, `-1` sentinel |
| Tests | `--self-test` (all statement examples) in both C# binaries | `--self-test` | `go test` table tests |

**C# (AOT) vs C# (JIT)** are the same code; the difference is how it becomes machine code (ahead of time vs by the
runtime at launch). The algorithm is identical everywhere; the languages differ mostly in how "no next color" is
expressed (`int?` pattern matching in C#, `std::optional` in C++, a sentinel in Go) and in parsing - C++ does a
branch-free table lookup computed at compile time, which is why its parse phase is the fastest.

### Rust, Python and Haskell

**Rust, Python and Haskell** implement exactly the same algorithm. Rust is written with iterators, `enum`/`match` and
the standard collections, without `unsafe` or external crates; Python is plain, readable standard-library code (no
NumPy); Haskell is pure functional code with strict containers, and its benchmark harness forces every result with
`Control.DeepSeq.force` so laziness cannot skip work.

| | Rust | Python | Haskell |
|---|---|---|---|
| Parse | `bytes()` + `PALETTE.iter().position` (panics on an unknown colour) | `PALETTE.index(c)` per character | `elemIndex c palette` on the filtered `String` |
| Step distance | `match (to + N - from) % N { 0 => N, d => d }` | `(to - frm) % N or N` (Python's `%` is never negative) | `case … of 0 -> n` |
| Part 1 | `iter().fold((total, pos), …)` | plain `for` loop | strict `foldl'` with bang patterns |
| Part 2 counts | `[i64; 6]` array, `std::mem::take` to drain, `let … else` when no colour is left | `list.count` per colour, `next(…, None)` for "next colour" | `Data.IntMap.Strict` of counts, recursion `go` with a list comprehension for the next colour |
| Tests | `cargo test` | `unittest` | `--self-test` |

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All implementations (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell) produce identical answers on the real input (answers are not published
because the input is private).

**Benchmark summary** (details, charts and points below).

* In-process total (parse + part 1 + part 2): Rust 1.9 µs, C++ 3.6 µs, Go 7.7 µs, C# (JIT) 8.1 µs, C# (AOT) 12.4 µs,
  Haskell 57 µs, Python 103 µs. The work itself is about 1 µs; the rest is parsing, where Rust's byte iterator with a
  6-byte palette search is the cheapest. Python runs every step through the interpreter (≈ 30× C++).
* Whole process: Rust 0.68 ms, C++ 1.2 ms, Go 1.2 ms, Haskell 1.6 ms, C# (AOT) 1.8 ms, Python 11 ms, **C# (JIT) 32 ms**.
* Peak memory: Go 2.1 MB and Rust 2.1 MB (tie), C# (AOT) 3.5 MB, C++ 3.6 MB, Haskell 4.3 MB, Python 8.6 MB,
  **C# (JIT) 27 MB**.
* Points: speed – Rust +1, Python −1; memory – Go +0.5 and Rust +0.5 (tie), C# (JIT) −1.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-07T07:59:23+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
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
| C# (AOT) | 10.87 | 0.983 | 0.588 | 12.44 | 1.77 ± 0.32 | 1.28 | 3.5 |
| C# (JIT) | 5.58 | 1.75 | 0.805 | 8.13 | 31.88 ± 4.28 | 28.23 | 27.0 |
| C++ | 1.85 | 1.12 | 0.606 | 3.57 | 1.15 ± 0.24 | 0.83 | 3.6 |
| Go | 5.87 | 1.24 | 0.600 | 7.71 | 1.21 ± 0.20 | 0.84 | 2.1 |
| Rust | 0.564 | 0.756 | 0.556 | 1.88 | 0.68 ± 0.13 | 0.43 | 2.1 |
| Python | 22.69 | 46.19 | 34.06 | 102.9 | 11.38 ± 1.47 | 9.78 | 8.6 |
| Haskell | 29.56 | 7.00 | 20.06 | 56.62 | 1.62 ± 0.57 | 1.09 | 4.3 |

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
    title "Day 2: speed (scored), parse+P1+P2 median (µs)"
    x-axis ["C# (AOT) 12.4", "C# (JIT) 8.13", "C++ 3.57", "Go 7.71", "Rust 1.88", "Python 102.9", "Haskell 56.6"]
    y-axis "time, µs" 0 --> 200
    bar [12.4, 8.13, 3.57, 7.71, -200, -200, 56.6]
    bar [-200, -200, -200, -200, 1.88, -200, -200]
    bar [-200, -200, -200, -200, -200, 102.9, -200]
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
    title "Day 2: parse, in-process median (µs)"
    x-axis ["C# (AOT) 10.9", "C# (JIT) 5.58", "C++ 1.85", "Go 5.87", "Rust 0.56", "Python 22.7", "Haskell 29.6"]
    y-axis "time, µs" 0 --> 40
    bar [10.9, 5.58, 1.85, 5.87, -40, 22.7, -40]
    bar [-40, -40, -40, -40, 0.56, -40, -40]
    bar [-40, -40, -40, -40, -40, -40, 29.6]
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
    title "Day 2: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 0.98", "C# (JIT) 1.75", "C++ 1.12", "Go 1.24", "Rust 0.76", "Python 46.2", "Haskell 7"]
    y-axis "time, µs" 0 --> 60
    bar [0.98, 1.75, 1.12, 1.24, -60, -60, 7.0]
    bar [-60, -60, -60, -60, 0.76, -60, -60]
    bar [-60, -60, -60, -60, -60, 46.2, -60]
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
    title "Day 2: part 2, in-process median (µs)"
    x-axis ["C# (AOT) 0.59", "C# (JIT) 0.81", "C++ 0.61", "Go 0.6", "Rust 0.56", "Python 34.1", "Haskell 20.1"]
    y-axis "time, µs" 0 --> 40
    bar [0.59, 0.81, 0.61, 0.6, -40, -40, 20.1]
    bar [-40, -40, -40, -40, 0.56, -40, -40]
    bar [-40, -40, -40, -40, -40, 34.1, -40]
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
    title "Day 2: whole process, mean (ms)"
    x-axis ["C# (AOT) 1.77", "C# (JIT) 31.9", "C++ 1.15", "Go 1.21", "Rust 0.68", "Python 11.4", "Haskell 1.62"]
    y-axis "time, ms" 0 --> 40
    bar [1.77, -40, 1.15, 1.21, -40, 11.4, 1.62]
    bar [-40, -40, -40, -40, 0.68, -40, -40]
    bar [-40, 31.9, -40, -40, -40, -40, -40]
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
    title "Day 2: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.5", "C# (JIT) 27", "C++ 3.6", "Go 2.1", "Rust 2.1", "Python 8.6", "Haskell 4.3"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [3.5, -40, 3.6, -40, -40, 8.6, 4.3]
    bar [-40, -40, -40, 2.1, 2.1, -40, -40]
    bar [-40, 27.0, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 12.44 | 0 | 0 | 0 | **0** | 3.5 | **0** | **0** |
| C# (JIT) | 8.13 | 0 | 0 | 0 | **0** | 27.0 | **−1** | **−1** |
| C++ | 3.57 | 0 | 0 | 0 | **0** | 3.6 | **0** | **0** |
| Go | 7.71 | 0 | 0 | 0 | **0** | 2.1 | **+0.5** | **+0.5** |
| Rust | 1.88 | +0.25 | +0.25 | +0.5 | **+1** | 2.1 | **+0.5** | **+1.5** |
| Python | 102.9 | −0.25 | −0.25 | −0.5 | **−1** | 8.6 | **0** | **−1** |
| Haskell | 56.62 | 0 | 0 | 0 | **0** | 4.3 | **0** | **0** |

<!-- BENCH:END -->
