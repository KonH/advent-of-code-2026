# Day 11: Sprawling Warehouse

[Puzzle page](https://adventofcode.com/2026/day/11) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

The input is a small straight-line program (185 lines in my input) for a machine with a single register, the
**accumulator** (`acc`). Every line is one of two instructions:

* `acc = acc + X` – add `X` to the accumulator (`X` may be negative);
* `acc = X - acc` – replace the accumulator by `X` minus its current value (a "reflection" around `X / 2`).

Any line may end with a condition, `if acc < Y` or `if acc > Y`; then the instruction is executed only when the
condition is true for the **current** accumulator, otherwise the line is skipped. The program always runs from the
first line to the last, once. All numbers are integers, possibly negative and quite large (up to ~5·10¹³ in my input).

Tiny example: with `acc = 11`, the line `acc = acc + -3` gives 8, and then `acc = 93 - acc` gives 85. With
`acc = 90`, `acc = acc + 10 if acc < 100` gives 100; running it again does nothing because 100 < 100 is false.

* **Part 1** – start with `acc = 2026` (the item number), run the program and report the final accumulator.
  On the statement's 12-line example the result is 3545.
* **Part 2** – the program is actually used the other way round: the starting value is a *location ID* and the result
  is the item stored there. Location IDs are arbitrary integers (also negative). Count how many location IDs make
  the program output the item number 2026. On the statement's example there are exactly 40 such IDs, from 412 to 507.

## Approach

**Part 1** is a direct simulation: set `acc = 2026`, go through the instructions in order, execute each one whose
condition holds, and print the final value. It is `O(n)` for `n` instructions – a few microseconds at most.

**Part 2** cannot be brute-forced: location IDs are unbounded integers, and the IDs that work are spread over a huge
range, so we go **backwards** instead, from the wanted output to all possible inputs.

1. Represent a set of integers as a list of disjoint closed intervals `[lo, hi]` (an end may be ±∞, written with
   sentinel values far outside any real number that occurs). Start with the single interval `[2026, 2026]`.
2. Walk the instructions from last to first. For each instruction compute, for every interval of *outputs*, all
   *inputs* that produce such an output:
   * **no condition**, `acc = acc + X`: the input is `output − X`, so shift the interval by `−X`;
   * **no condition**, `acc = X - acc`: the input is `X − output`, so reflect the interval (`[lo, hi] → [X − hi, X − lo]`);
   * **with a condition**: the input line is split into two regions – the *taken* region where the condition holds
     (`(−∞, Y−1]` for `<`, `[Y+1, +∞)` for `>`) and the *skipped* region (the rest). An input from the taken region
     produces `f(input)`, an input from the skipped region produces itself. So the preimage is
     `(f⁻¹(outputs) ∩ taken) ∪ (outputs ∩ skipped)`. Each of the two parts may be empty, one piece or – nothing else,
     because both regions are intervals.
3. Sort the resulting intervals and merge overlapping or adjacent ones, so every integer is represented exactly once.
4. After the first instruction, add up the lengths `hi − lo + 1` of all intervals.

Why it is correct: every instruction maps intervals to intervals (it is `a + X` or `X − a` on pieces of the line), and
the case distinction "condition true / false" splits the input line into two intervals. So the set of values that end
at 2026 is always a finite union of intervals, and the backward step enumerates *all* preimages of each interval
without duplicates (taken and skipped regions are disjoint). The count is finite because the statement asks for a
number; the code would notice an unbounded interval at the end.

Complexity: one backward step can at most double the number of intervals, but merging keeps them disjoint; in
practice the set grows to about 1.2·10⁵ intervals for 185 instructions. Each step sorts `k` intervals, so the total is
`O(Σ k log k)` – roughly 8–200 ms depending on the language. All intermediate endpoints stay below ~1.1·10¹⁴ and the
answer below 10¹⁵, so 64-bit integers are enough everywhere. Part 2 takes ≥ 99.8 % of the in-process time in every
language; the expensive part is sorting the interval lists at every step.

### Algorithm

```mermaid
flowchart LR
    IN(["input file"]) --> PARSE["Parse lines into instructions:<br/>add X / reflect X, condition &lt; Y, &gt; Y or none"]
    PARSE --> P1["Part 1"]
    PARSE --> P2["Part 2"]
    subgraph PART1 ["Part 1 – run forwards"]
        START["acc = 2026"] --> STEP["next instruction:<br/>condition true? apply it : skip"]
        STEP -->|"more lines"| STEP
        STEP -->|"end of program"| FIN["final acc"]
    end
    subgraph PART2 ["Part 2 – run backwards with intervals"]
        TARGET["output set = {[2026, 2026]}"] --> BACK["previous instruction:<br/>preimages of every interval"]
        BACK --> CASES{"condition?"}
        CASES -->|"none"| INV["shift by −X<br/>or reflect X − out"]
        CASES -->|"if …"| SPLIT["(inverse ∩ taken region)<br/>∪ (outputs ∩ skipped region)"]
        INV --> MERGE["sort and merge intervals"]
        SPLIT --> MERGE
        MERGE -->|"more lines"| BACK
        MERGE -->|"first line reached"| SUM["sum of interval lengths"]
    end
    P1 --> START
    P2 --> TARGET
    FIN --> OUT1(["part 1 answer"])
    SUM --> OUT2(["part 2 answer"])
```

### Worked example

Part 1 on the statement's example, `acc` starts at 2026:

| # | instruction | condition | acc after |
|---:|---|---|---:|
| 1 | `acc = acc + 48 if acc < 460` | 2026 < 460 false → skip | 2026 |
| 2 | `acc = 1538 - acc` | – | −488 |
| 3 | `acc = 2109 - acc if acc > 1055` | false → skip | −488 |
| 4 | `acc = acc + 513` | – | 25 |
| 5 | `acc = acc + -8 if acc > 1554` | false → skip | 25 |
| 6 | `acc = 3937 - acc` | – | 3912 |
| 7 | `acc = 4773 - acc if acc > 2385` | true | 861 |
| 8 | `acc = acc + 1 if acc > 2380` | false → skip | 861 |
| 9 | `acc = 4765 - acc if acc < 2382` | true | 3904 |
| 10 | `acc = acc + -1 if acc < 2384` | false → skip | 3904 |
| 11 | `acc = 4769 - acc if acc < 2385` | false → skip | 3904 |
| 12 | `acc = acc + -359` | – | **3545** |

Part 2, a tiny program of two lines, counting the starts that end at 7:

```
acc = acc + 2
acc = acc + 3 if acc < 7
```

* Start from the outputs `[7, 7]` and undo the last line `acc = acc + 3 if acc < 7`.
  Taken region `acc < 7`, i.e. `(−∞, 6]`: the input would be `7 − 3 = 4`, and 4 ≤ 6 ✔ → `[4, 4]`.
  Skipped region `[7, +∞)`: the input equals the output 7, and 7 ≥ 7 ✔ → `[7, 7]`. Set: `[4, 4], [7, 7]`.
* Undo the first line `acc = acc + 2`: shift both intervals by −2 → `[2, 2], [5, 5]`.

Answer: 1 + 1 = **2** starts. Check forwards: 2 → 4 → 7 (4 < 7, so +3), and 5 → 7 → 7 (7 < 7 is false, skipped).

On the statement's example the same backward walk ends with 19 small intervals containing exactly the 40 listed
location IDs (412, 415, 416, …, 507).

## Implementation notes per language

The same algorithm everywhere: parse each line into (operation, `X`, condition, `Y`); part 1 is a loop over the
instructions; part 2 keeps a dynamic array of `(lo, hi)` intervals, computes preimages for each instruction from the
end, then sorts and merges them in place.

| | C# (.NET 10) – AOT and JIT | C++23 | Go |
|---|---|---|---|
| Parse | `string.Split` on lines and spaces, `readonly record struct Instruction`, `enum Cond` | token scan over a `string_view` with `from_chars`, `struct Instruction` | `strings.Fields`, `Instruction` struct |
| Part 1 | `foreach` over the instructions, `switch` expression for the condition | range-`for`, `switch` on the condition | `for` loop, `switch` on the condition |
| Part 2 | `List<(long, long)>`, `List.Sort`, two buffers swapped each step | `std::vector<Interval>`, `std::ranges::sort`, `std::optional` intersection | `[]Interval`, `slices.SortFunc`, `slices.Backward` |
| Tests | `--self-test` in the C# binary | `--self-test` in the binary | `go test` |

C# (AOT) vs C# (JIT): same sources; AOT is a self-contained Native AOT executable, JIT is the ordinary
framework-dependent Release build. Surprisingly, in process C# (JIT) is clearly faster on part 2 (≈ 16.3 ms vs
≈ 26.2 ms for AOT): after the 600 ms warm-up the tiered JIT with dynamic PGO optimises the hot interval loop for the
actual data, while Native AOT uses statically compiled code. The whole-process numbers reverse this: ≈ 31 ms and
15.3 MB for AOT versus ≈ 113 ms and 40.3 MB for JIT, which has to load the runtime and compile on start-up.

| | Rust | Python | Haskell |
|---|---|---|---|
| Parse | `lines` + `split_whitespace`, `struct Instruction`, `enum Cond` | `splitlines` + `split`, `NamedTuple` | `lines` + `words`, strict `Instruction` record, `Cond` ADT |
| Part 1 | `fold` over the instructions | `for` loop over tuples | strict `foldl'` |
| Part 2 | `Vec<(i64, i64)>`, `sort_unstable`, `Option` from `then_some` | lists of tuples, `sorted`, `math.inf` for unbounded ends | list of `(Int, Int)`, `Data.List.sort`, recursive merge |
| Tests | `cargo test` | `unittest` (`test_solution.py`) | `--self-test` in the binary |

Differences between the languages: data structures and algorithm are identical, so part 2 mostly measures sorting and
allocation of short-lived interval lists. Rust is fastest (≈ 7.6 ms in process): compact tuples and a fast unstable
sort. C++ (≈ 14.8 ms) and C# JIT (≈ 16.3 ms) follow, then Go (≈ 22.7 ms, `slices.SortFunc` calls a comparator
function) and C# AOT (≈ 26.2 ms). Haskell (≈ 163 ms) pays for immutable lists that are rebuilt and re-sorted at every
step, Python (≈ 202 ms) for interpreted loops, although its C-implemented `sorted` keeps it in the same range.
Parse is negligible everywhere except Haskell (≈ 0.72 ms, lazy `String` splitting); part 1 takes only 1–20 µs.
Memory: the interval lists (up to ~10⁵ entries) add a few MB; Rust (5.9 MB) and C++ (7.3 MB) are leanest, Go 13.1 MB
and C# AOT 15.3 MB follow, while C# JIT (40.3 MB, runtime + JIT), Haskell (46.8 MB) and Python (54.7 MB) need much more.

Tests in every language cover the statement's small snippets, the 12-line example for part 1 (3545) and for part 2
(40, plus the exact list of 40 location IDs); Go, Rust and Python additionally brute-force all starts from −100 000
to 100 000 on the example and confirm that exactly 40 of them end at 2026.

## Results

| Part | Result |
|---|---|
| 1 | accepted (answer not published) |
| 2 | accepted (answer not published) |

All implementations (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell) produce identical answers on the real input
(answers are not published because the input is private).

Benchmark summary: Rust is the fastest overall (≈ 7.6 ms in process) and the leanest (5.9 MB); Python is the slowest
(≈ 202 ms) and uses the most memory (54.7 MB). Points (generated below): Speed is weighted – part 1 best +0.25 / worst
−0.25, part 2 best +0.25 / worst −0.25, total parse + part 1 + part 2 best +0.5 / worst −0.5; Memory (peak RSS) best
+1 / worst −1; ties on the displayed value share the points.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-11T06:33:29+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.18.66+.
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
| C# (AOT) | 46.33 | 1.40 | 26170.0 | 26217.7 | 31.11 ± 1.69 | 28.82 | 15.3 |
| C# (JIT) | 46.19 | 2.50 | 16273.2 | 16321.9 | 113.32 ± 7.64 | 107.46 | 40.3 |
| C++ | 16.19 | 1.39 | 14779.8 | 14797.4 | 16.30 ± 0.99 | 15.69 | 7.3 |
| Go | 45.80 | 1.27 | 22697.9 | 22745.0 | 25.55 ± 1.11 | 23.83 | 13.1 |
| Rust | 35.12 | 1.47 | 7552.6 | 7589.2 | 8.18 ± 0.26 | 7.83 | 5.9 |
| Python | 110.0 | 19.37 | 201591.8 | 201721.1 | 227.24 ± 5.55 | 218.93 | 54.7 |
| Haskell | 719.8 | 5.01 | 162098.7 | 162823.6 | 168.24 ± 6.47 | 160.09 | 46.8 |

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
    title "Day 11: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 26.2", "C# (JIT) 16.3", "C++ 14.8", "Go 22.7", "Rust 7.59", "Python 201.7", "Haskell 162.8"]
    y-axis "time, ms" 0 --> 300
    bar [26.2, 16.3, 14.8, 22.7, -300, -300, 162.8]
    bar [-300, -300, -300, -300, 7.59, -300, -300]
    bar [-300, -300, -300, -300, -300, 201.7, -300]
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
    title "Day 11: parse, in-process median (µs)"
    x-axis ["C# (AOT) 46.3", "C# (JIT) 46.2", "C++ 16.2", "Go 45.8", "Rust 35.1", "Python 110", "Haskell 719.8"]
    y-axis "time, µs" 0 --> 900
    bar [46.3, 46.2, -900, 45.8, 35.1, 110.0, -900]
    bar [-900, -900, 16.2, -900, -900, -900, -900]
    bar [-900, -900, -900, -900, -900, -900, 719.8]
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
    title "Day 11: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 1.4", "C# (JIT) 2.5", "C++ 1.39", "Go 1.27", "Rust 1.47", "Python 19.4", "Haskell 5.01"]
    y-axis "time, µs" 0 --> 30
    bar [1.4, 2.5, 1.39, -30, 1.47, -30, 5.01]
    bar [-30, -30, -30, 1.27, -30, -30, -30]
    bar [-30, -30, -30, -30, -30, 19.4, -30]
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
    title "Day 11: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 26.2", "C# (JIT) 16.3", "C++ 14.8", "Go 22.7", "Rust 7.55", "Python 201.6", "Haskell 162.1"]
    y-axis "time, ms" 0 --> 300
    bar [26.2, 16.3, 14.8, 22.7, -300, -300, 162.1]
    bar [-300, -300, -300, -300, 7.55, -300, -300]
    bar [-300, -300, -300, -300, -300, 201.6, -300]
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
    title "Day 11: whole process, mean (ms)"
    x-axis ["C# (AOT) 31.1", "C# (JIT) 113.3", "C++ 16.3", "Go 25.5", "Rust 8.18", "Python 227.2", "Haskell 168.2"]
    y-axis "time, ms" 0 --> 300
    bar [31.1, 113.3, 16.3, 25.5, -300, -300, 168.2]
    bar [-300, -300, -300, -300, 8.18, -300, -300]
    bar [-300, -300, -300, -300, -300, 227.2, -300]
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
    title "Day 11: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 15.3", "C# (JIT) 40.3", "C++ 7.3", "Go 13.1", "Rust 5.9", "Python 54.7", "Haskell 46.8"]
    y-axis "peak RSS, MB" 0 --> 70
    bar [15.3, 40.3, 7.3, 13.1, -70, -70, 46.8]
    bar [-70, -70, -70, -70, 5.9, -70, -70]
    bar [-70, -70, -70, -70, -70, 54.7, -70]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 26217.7 | 0 | 0 | 0 | **0** | 15.3 | **0** | **0** |
| C# (JIT) | 16321.9 | 0 | 0 | 0 | **0** | 40.3 | **0** | **0** |
| C++ | 14797.4 | 0 | 0 | 0 | **0** | 7.3 | **0** | **0** |
| Go | 22745.0 | +0.25 | 0 | 0 | **+0.25** | 13.1 | **0** | **+0.25** |
| Rust | 7589.2 | 0 | +0.25 | +0.5 | **+0.75** | 5.9 | **+1** | **+1.75** |
| Python | 201721.1 | −0.25 | −0.25 | −0.5 | **−1** | 54.7 | **−1** | **−2** |
| Haskell | 162823.6 | 0 | 0 | 0 | **0** | 46.8 | **0** | **0** |

<!-- BENCH:END -->
