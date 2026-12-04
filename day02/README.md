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

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All implementations (C# AOT, C# JIT, C++, Go) produce identical answers on the real input (answers are not published
because the input is private).

**Benchmark summary** (details, charts and points below). In-process total (parse + part 1 + part 2): C++ 2.8 µs,
Go 6.9 µs, C# (JIT) 6.9 µs, C# (AOT) 11.4 µs - the work itself is about 1 µs, the rest is parsing. Whole process: C++ 1.0 ms,
Go 1.1 ms, C# (AOT) 1.6 ms, **C# (JIT) 27 ms**. Peak memory: Go 2.1 MB, C# (AOT) 3.5 MB, C++ 3.6 MB, **C# (JIT) 27 MB**.
At microsecond scale the in-process differences are within measurement noise of each other except C++ vs C# (AOT).

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-04T08:41:34+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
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
| C# (AOT) | 10.02 | 0.844 | 0.529 | 11.39 | 1.61 ± 0.93 | 1.09 | 3.5 |
| C# (JIT) | 4.82 | 1.40 | 0.707 | 6.93 | 27.01 ± 4.49 | 24.05 | 27.1 |
| C++ | 1.49 | 0.777 | 0.489 | 2.75 | 1.02 ± 0.34 | 0.73 | 3.6 |
| Go | 5.26 | 1.11 | 0.539 | 6.91 | 1.10 ± 0.25 | 0.77 | 2.1 |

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
    title "Day 2: speed (scored), parse+P1+P2 median (µs)"
    x-axis ["C# (AOT) 11.4", "C# (JIT) 6.93", "C++ 2.75", "Go 6.91"]
    y-axis "time, µs" 0 --> 20
    bar [-20, 6.93, -20, 6.91]
    bar [-20, -20, 2.75, -20]
    bar [11.4, -20, -20, -20]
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
    title "Day 2: parse, in-process median (µs)"
    x-axis ["C# (AOT) 10", "C# (JIT) 4.82", "C++ 1.49", "Go 5.26"]
    y-axis "time, µs" 0 --> 20
    bar [-20, 4.82, -20, 5.26]
    bar [-20, -20, 1.49, -20]
    bar [10.0, -20, -20, -20]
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
    title "Day 2: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 0.84", "C# (JIT) 1.4", "C++ 0.78", "Go 1.11"]
    y-axis "time, µs" 0 --> 2
    bar [0.84, -2, -2, 1.11]
    bar [-2, -2, 0.78, -2]
    bar [-2, 1.4, -2, -2]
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
    title "Day 2: part 2, in-process median (µs)"
    x-axis ["C# (AOT) 0.53", "C# (JIT) 0.71", "C++ 0.49", "Go 0.54"]
    y-axis "time, µs" 0 --> 1
    bar [0.53, -1, -1, 0.54]
    bar [-1, -1, 0.49, -1]
    bar [-1, 0.71, -1, -1]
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
    title "Day 2: whole process, mean (ms)"
    x-axis ["C# (AOT) 1.61", "C# (JIT) 27", "C++ 1.02", "Go 1.1"]
    y-axis "time, ms" 0 --> 40
    bar [1.61, -40, -40, 1.1]
    bar [-40, -40, 1.02, -40]
    bar [-40, 27.0, -40, -40]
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
    title "Day 2: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.5", "C# (JIT) 27.1", "C++ 3.6", "Go 2.1"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [3.5, -40, 3.6, -40]
    bar [-40, -40, -40, 2.1]
    bar [-40, 27.1, -40, -40]
```

### Points

Two separate categories, decided only among the four main implementations (C# AOT, C# JIT, C++, Go): **Speed**
(in-process parse + part 1 + part 2, median) and **Memory** (peak RSS of the whole process). Best 🟩 +1, worst 🟥 −1,
the rest 0; ties are judged on the displayed value (speed to 3 significant digits, memory to 0.1 MB) and tied
winners/losers split the point. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Speed (parse+P1+P2), µs | Speed pts | Peak RSS, MB | Memory pts | Day total |
|---|---:|:---:|---:|:---:|:---:|
| C# (AOT) | 11.39 | −1 | 3.5 | 0 | −1 |
| C# (JIT) | 6.93 | 0 | 27.1 | −1 | −1 |
| C++ | 2.75 | +1 | 3.6 | 0 | +1 |
| Go | 6.91 | 0 | 2.1 | +1 | +1 |

<!-- BENCH:END -->
