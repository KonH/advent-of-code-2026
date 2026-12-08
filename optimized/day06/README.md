# Optimized day 6: Obscured Airfield

[Puzzle page](https://adventofcode.com/2026/day/6) · Baseline (idiomatic) solutions and the problem statement in
my own words: [`day06`](../../day06/README.md) · Rules and build flags of the optimized set:
[`optimized/README.md`](../README.md)

## Where the baseline spends its time

The input lists the wires of a 41 × 41 grid of lights (1 681 lights, 3 280 wires) in random order. The baseline
builds adjacency lists with a duplicate check, then runs breadth-first searches from corners to give every light its
row and column (graph distance = Manhattan distance). Parse is the largest phase (C++ 187 µs, Rust 202, Go 275,
Haskell 6.4 ms, Python 1.3 ms: number parsing and growing lists), and each part runs its own BFS over all lights
(part 1 44–70 µs, part 2 49–75 µs in the compiled languages).

## Optimizations

1. **Parse with a separator bitmask and fixed 4-slot rows.** An AVX-512 compare finds all separators of 64 bytes
   at once; every number is converted from the 8 bytes before its separator with SWAR; wires are appended
   branch-free to two `u16` edge arrays and then written into fixed 4-slot adjacency rows (`deg[a]++`) **without a
   duplicate test**: a complete n × n grid has exactly `2n(n−1)` distinct wires, so a matching wire count (and no
   degree > 4) proves there were no duplicates; otherwise a slow path rebuilds with the test. Parse: C++ 187 →
   17.6 µs, Rust 202 → 15.8 µs, C# AOT 213 → 31 µs.
2. **Part 1 without BFS.** From a corner (degree 2) walk the main diagonal using local structure only: after
   `P → Q` the next diagonal light is the common neighbour (other than Q) of Q's two neighbours that are not adjacent
   to P. After `n/2` steps the walk is at the centre. Part 1: C++ 44 → 0.39 µs, C# AOT 69 → 0.25 µs.
3. **Part 2 without BFS.** Rebuild the grid row by row – row 0 is the border walk from a corner, every next cell is
   "the neighbour of the cell above that is not its left / right / upper neighbour" – and stop as soon as the four
   lights that matter (anchors 1, 2, 3 and the target) are placed; then try the 8 symmetries as in the baseline.
   Part 2: C++ 49 → 5.1 µs, Rust 55 → 5.3 µs.

### Per language

| Variant | Parse | Part 1 | Part 2 | Total (baseline → optimized) |
|---|---|---|---|---|
| C++ | single byte pass, running line head, 4-slot rows, SWAR duplicate test (one 64-bit compare of the 4 slots) | diagonal walk | row-by-row rebuild until the anchors are placed | 280 → 23.0 µs (12×) |
| Rust | AVX-512 separator mask + SWAR numbers, count-proves-no-duplicates | same | same | 317 → 21.4 µs (15×) |
| C# (AOT / JIT) | same with `Vector512` | same | same | AOT 357 → 39.5 µs (9.0×), JIT 304 → 35.9 µs (8.5×) |
| Go | same with `simd/archsimd` (`GOEXPERIMENT=simd`) | same | same | 420 → 50.4 µs (8.3×) |
| Python | one `partition`/`split` per line, ids stay `bytes` (≈5 000 fewer `int()` calls) | diagonal walk with set algebra | locates only the four lights that matter | 3.82 → 1.10 ms (3.5×) |
| Haskell | two strict passes over the `ByteString` with `unsafeIndex` straight into unboxed 4-slot rows in `ST` | diagonal walk | no grid at all: label the border once, walk straight from each of the four lights to the border – the border light reached and the step count give row and column | 11.6 ms → 109 µs (106×) |

### What did not work / limits

* After the algorithmic change parse is 75–99 % of the run time in every language; the parts are now a few
  hundred nanoseconds (part 1) to a few microseconds (part 2).
* Python still spends 853 µs in parse – one Python-level iteration per line is the floor without third-party
  libraries.

## Correctness

All seven variants print the same answers as the baseline (`scripts/run.sh -O 6` → `AGREE`); the puzzle examples are
kept as tests, plus randomly shuffled grids (random ids and wire order) compared with the known layout.

The generated table below has the speed-up of every phase; the charts draw each language's baseline result as a
translucent ghost bar behind the solid optimized bar.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-08T09:58:03+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.18.66+.
Toolchains: .NET 10.0.404, g++ (Debian 14.2.0-19) 14.2.0, go version go1.27.3 linux/amd64, rustc 1.100.1 (20ddd0171 2026-11-25), Python 3.13.5 (CPython), GHC 9.10.3.
C# is measured in two modes built from the same sources: **C# (AOT)** is a self-contained Native AOT executable
(`PublishAot`), **C# (JIT)** is the ordinary framework-dependent Release build executed by the .NET runtime
(tiered JIT, dynamic PGO and other defaults, no ReadyToRun).

This is the **optimized set**: build flags and per-language techniques are listed in [`optimized/README.md`](../README.md) and in the notes above.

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
| C# (AOT) | 31.43 | 0.246 | 7.85 | 39.53 | 1.72 ± 0.34 | 1.19 | 3.6 |
| C# (JIT) | 27.80 | 0.201 | 7.89 | 35.90 | 33.14 ± 3.29 | 30.08 | 28.4 |
| C++ | 17.56 | 0.386 | 5.08 | 23.02 | 1.14 ± 0.16 | 0.81 | 3.8 |
| Go | 35.90 | 0.502 | 13.96 | 50.36 | 1.18 ± 0.20 | 0.84 | 2.1 |
| Rust | 15.81 | 0.289 | 5.34 | 21.44 | 0.62 ± 0.14 | 0.42 | 2.1 |
| Python | 852.7 | 48.60 | 198.4 | 1099.8 | 11.95 ± 1.36 | 10.24 | 9.9 |
| Haskell | 68.17 | 3.50 | 37.67 | 109.3 | 1.57 ± 0.26 | 1.07 | 5.4 |

### Optimized vs baseline

Speed-up = baseline time / optimized time of the same language (same machine, same protocol; the baseline numbers are those in [`day06/bench/results.json`](../../day06/bench/results.json)). Points are scored separately within each set.

| Implementation | Baseline total, µs | Optimized total, µs | Speed-up | Parse | Part 1 | Part 2 | Peak RSS, MB (baseline → optimized) | Day points (baseline → optimized) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| C# (AOT) | 357.4 | 39.53 | **9.0×** (−89%) | 6.8× | 279.6× | 9.6× | 3.9 → 3.6 | 0 → 0 |
| C# (JIT) | 303.7 | 35.90 | **8.5×** (−88%) | 6.5× | 287.0× | 8.2× | 30.4 → 28.4 | −1 → −0.75 |
| C++ | 280.2 | 23.02 | **12.2×** (−92%) | 10.7× | 114.2× | 9.7× | 3.8 → 3.8 | +1 → +0.25 |
| Go | 419.6 | 50.36 | **8.3×** (−88%) | 7.6× | 139.6× | 5.4× | 2.8 → 2.1 | 0 → +0.5 |
| Rust | 316.6 | 21.44 | **14.8×** (−93%) | 12.8× | 206.6× | 10.2× | 2.3 → 2.1 | +1 → +1 |
| Python | 3819.5 | 1099.8 | **3.5×** (−71%) | 1.5× | 26.6× | 6.2× | 12.6 → 9.9 | 0 → −1 |
| Haskell | 11598.3 | 109.3 | **106.1×** (−99%) | 93.8× | 770.3× | 66.6× | 11.1 → 5.4 | −1 → 0 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.
**Ghosts:** the translucent bar behind each solid bar is the same language's *baseline* result (idiomatic set, [`day06`](../../day06/README.md)); the label shows the optimized value and its change vs the baseline.

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1330
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc59, #2ea44f59, #d73a4959, #7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Optimized day 6: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 0.04 (−89%)", "C# (JIT) 0.036 (−88%)", "C++ 0.023 (−92%)", "Go 0.05 (−88%)", "Rust 0.021 (−93%)", "Python 1.1 (−71%)", "Haskell 0.11 (−99%)"]
    y-axis "time, ms" 0 --> 20
    bar [0.36, 0.3, 0.28, 0.42, -20, -20, 11.6]
    bar [-20, -20, -20, -20, 0.32, -20, -20]
    bar [-20, -20, -20, -20, -20, 3.82, -20]
    bar [0.04, 0.036, 0.023, 0.05, -20, -20, 0.11]
    bar [-20, -20, -20, -20, 0.021, -20, -20]
    bar [-20, -20, -20, -20, -20, 1.1, -20]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1330
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc59, #2ea44f59, #d73a4959, #7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Optimized day 6: parse, in-process median (µs)"
    x-axis ["C# (AOT) 31.4 (−85%)", "C# (JIT) 27.8 (−85%)", "C++ 17.6 (−91%)", "Go 35.9 (−87%)", "Rust 15.8 (−92%)", "Python 852.7 (−35%)", "Haskell 68.2 (−99%)"]
    y-axis "time, µs" 0 --> 8000
    bar [213.1, 181.6, 187.0, 274.6, -8000, -8000, 6391.6]
    bar [-8000, -8000, -8000, -8000, 202.2, -8000, -8000]
    bar [-8000, -8000, -8000, -8000, -8000, 1305.9, -8000]
    bar [31.4, 27.8, 17.6, 35.9, -8000, -8000, 68.2]
    bar [-8000, -8000, -8000, -8000, 15.8, -8000, -8000]
    bar [-8000, -8000, -8000, -8000, -8000, 852.7, -8000]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1330
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc59, #2ea44f59, #d73a4959, #7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Optimized day 6: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 0.25 (−99.6%)", "C# (JIT) 0.2 (−99.7%)", "C++ 0.39 (−99%)", "Go 0.5 (−99%)", "Rust 0.29 (−99.5%)", "Python 48.6 (−96%)", "Haskell 3.5 (−99.9%)"]
    y-axis "time, µs" 0 --> 4000
    bar [68.8, -4000, 44.1, 70.1, 59.7, -4000, 2695.9]
    bar [-4000, 57.7, -4000, -4000, -4000, -4000, -4000]
    bar [-4000, -4000, -4000, -4000, -4000, 1293.1, -4000]
    bar [0.25, -4000, 0.39, 0.5, 0.29, -4000, 3.5]
    bar [-4000, 0.2, -4000, -4000, -4000, -4000, -4000]
    bar [-4000, -4000, -4000, -4000, -4000, 48.6, -4000]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1330
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc59, #2ea44f59, #d73a4959, #7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Optimized day 6: part 2, in-process median (µs)"
    x-axis ["C# (AOT) 7.85 (−90%)", "C# (JIT) 7.89 (−88%)", "C++ 5.08 (−90%)", "Go 14 (−81%)", "Rust 5.34 (−90%)", "Python 198.4 (−84%)", "Haskell 37.7 (−98%)"]
    y-axis "time, µs" 0 --> 3000
    bar [75.5, 64.4, -3000, 74.9, 54.8, -3000, 2510.7]
    bar [-3000, -3000, 49.1, -3000, -3000, -3000, -3000]
    bar [-3000, -3000, -3000, -3000, -3000, 1220.5, -3000]
    bar [7.85, 7.89, -3000, 14.0, 5.34, -3000, 37.7]
    bar [-3000, -3000, 5.08, -3000, -3000, -3000, -3000]
    bar [-3000, -3000, -3000, -3000, -3000, 198.4, -3000]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1330
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc59, #2ea44f59, #d73a4959, #7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Optimized day 6: whole process, mean (ms)"
    x-axis ["C# (AOT) 1.72 (−27%)", "C# (JIT) 33.1 (−31%)", "C++ 1.14 (−28%)", "Go 1.18 (−46%)", "Rust 0.62 (−49%)", "Python 12 (−63%)", "Haskell 1.57 (−91%)"]
    y-axis "time, ms" 0 --> 60
    bar [2.35, -60, 1.59, 2.2, -60, 32.5, 18.2]
    bar [-60, -60, -60, -60, 1.23, -60, -60]
    bar [-60, 47.8, -60, -60, -60, -60, -60]
    bar [1.72, -60, 1.14, 1.18, -60, 12.0, 1.57]
    bar [-60, -60, -60, -60, 0.62, -60, -60]
    bar [-60, 33.1, -60, -60, -60, -60, -60]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1330
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc59, #2ea44f59, #d73a4959, #7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Optimized day 6: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.6 (−8%)", "C# (JIT) 28.4 (−7%)", "C++ 3.8 (−1%)", "Go 2.1 (−27%)", "Rust 2.1 (−9%)", "Python 9.9 (−22%)", "Haskell 5.4 (−51%)"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [3.9, -40, 3.8, -40, -40, 12.6, 11.1]
    bar [-40, -40, -40, 2.8, 2.3, -40, -40]
    bar [-40, 30.4, -40, -40, -40, -40, -40]
    bar [3.6, -40, 3.8, -40, -40, 9.9, 5.4]
    bar [-40, -40, -40, 2.1, 2.1, -40, -40]
    bar [-40, 28.4, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [optimized leaderboard in the root README](../../README.md#optimized-leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 39.53 | 0 | 0 | 0 | **0** | 3.6 | **0** | **0** |
| C# (JIT) | 35.90 | +0.25 | 0 | 0 | **+0.25** | 28.4 | **−1** | **−0.75** |
| C++ | 23.02 | 0 | +0.25 | 0 | **+0.25** | 3.8 | **0** | **+0.25** |
| Go | 50.36 | 0 | 0 | 0 | **0** | 2.1 | **+0.5** | **+0.5** |
| Rust | 21.44 | 0 | 0 | +0.5 | **+0.5** | 2.1 | **+0.5** | **+1** |
| Python | 1099.8 | −0.25 | −0.25 | −0.5 | **−1** | 9.9 | **0** | **−1** |
| Haskell | 109.3 | 0 | 0 | 0 | **0** | 5.4 | **0** | **0** |

<!-- BENCH:END -->
