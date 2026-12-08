# Optimized day 2: Fulminating Farmland

[Puzzle page](https://adventofcode.com/2026/day/2) · Baseline (idiomatic) solutions and the problem statement in
my own words: [`day02`](../../day02/README.md) · Rules and build flags of the optimized set:
[`optimized/README.md`](../README.md)

## Where the baseline spends its time

The program is 906 colour letters. The baseline maps every letter through a palette lookup into a list of colour
indexes (parse), walks it once adding `(c − p) mod 6` (part 1) and counts colours for the greedy part 2. Totals:
Rust 1.9 µs, C++ 3.6 µs, Go 7.7 µs, C# JIT 8.1 µs, C# AOT 12.4 µs, Haskell 57 µs, Python 103 µs. With so little
work, the cost is per letter: a `IndexOf`/`find` per letter in parse (C# AOT parse 10.9 µs, Go 5.9 µs) and a loop
with a loop-carried "current colour" in part 1.

## Optimizations

1. **64 letters per instruction in parse** – `(letter >> 1) & 15` is distinct for `r o y g b v`; one byte shuffle
   (AVX-512BW `vpshufb`) maps that nibble to the colour index and a second one back to the letter, so a lane is
   valid iff the round trip reproduces the input byte (validation for free). Parse: C++ 1.85 → 0.06 µs,
   C# AOT 10.9 → 0.06 µs, Rust 0.56 → 0.06 µs.
2. **Part 1 without a dependency chain** – the previous colour is simply the previous byte of the code array (a
   sentinel 0 in front for the red start), so all step costs are computed independently: vector subtract, add 6
   where the difference is ≤ 0, horizontal sum. In Python and Haskell the costs telescope further:
   `total = last colour + 6 · #(non-increasing steps)` – only one count is needed.
3. **Part 2 from six counts** – the greedy only needs how many instructions of each colour exist: six vector
   compare + popcount passes (or `bytes.count`), then at most six greedy moves.

### Per language

| Variant | Parse | Part 1 | Part 2 | Total (baseline → optimized) |
|---|---|---|---|---|
| C++ | AVX-512 shuffle round trip | vector step costs + reduction | `vpcmpeqb` + popcount per colour | 3.6 → 0.19 µs (19×) |
| Rust | same (`std::arch`; scalar fallback without AVX-512BW) | same | same | 1.9 → 0.21 µs (9×) |
| C# (AOT / JIT) | `Vector512` shuffle round trip | vector step costs | vector compare + `PopCount` | AOT 12.4 → 0.24 µs (52×), JIT 8.1 → 0.26 µs (31×) |
| Go | 256-entry table | SWAR: 8 step costs per `uint64` | SWAR zero-byte test + `bits.OnesCount64` | 7.7 → 1.9 µs (4×) |
| Python | `bytes.translate` deletes the palette letters to validate, `split`/`join` strips whitespace | big-integer SWAR: the colour indexes as one integer X, the previous colours as Y; `X + 8·ONES − Y` has a byte ≥ 9 exactly for increasing steps, isolated with a mask and counted with `int.bit_count()` | six `bytes.count` | 103 → 9.4 µs (11×) |
| Haskell | stays a strict `ByteString` (validated with a 256-entry unboxed table) | telescoped formula, one tight loop | six `B.count` (C loops) | 57 → 8.4 µs (6.7×) |

### What did not work / limits

* **Go has no AVX-512 here** – this day was written before `GOEXPERIMENT=simd` was adopted for days 4 and 6; the
  SWAR version is 4× faster than the baseline but still 10× slower than the vectorised C++/Rust/C#, mostly in
  parse (0.8 µs) and part 2 (0.8 µs).
* At ~0.2 µs per run the compiled variants are within a few tens of nanoseconds of each other, i.e. the clock
  overhead of the harness itself; further tuning would not be measurable.

## Correctness

All seven variants print the same answers as the baseline (`scripts/run.sh -O 2` → `AGREE`); the puzzle examples are
kept, plus a long random program compared with a plain scalar implementation (and, in Python, rejection of unknown
letters).

The generated table below has the speed-up of every phase; the charts draw each language's baseline result as a
translucent ghost bar behind the solid optimized bar.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-08T09:54:50+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.18.66+.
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
| C# (AOT) | 0.062 | 0.057 | 0.122 | 0.241 | 1.55 ± 0.40 | 1.06 | 3.7 |
| C# (JIT) | 0.080 | 0.060 | 0.120 | 0.260 | 25.20 ± 1.47 | 23.27 | 26.1 |
| C++ | 0.059 | 0.050 | 0.080 | 0.189 | 0.97 ± 0.22 | 0.70 | 3.7 |
| Go | 0.806 | 0.271 | 0.772 | 1.85 | 1.06 ± 0.38 | 0.73 | 1.9 |
| Rust | 0.055 | 0.044 | 0.108 | 0.207 | 0.56 ± 0.13 | 0.37 | 2.0 |
| Python | 1.00 | 4.31 | 4.07 | 9.38 | 6.93 ± 0.50 | 6.27 | 8.2 |
| Haskell | 2.08 | 1.85 | 4.50 | 8.43 | 1.18 ± 0.25 | 0.77 | 3.9 |

### Optimized vs baseline

Speed-up = baseline time / optimized time of the same language (same machine, same protocol; the baseline numbers are those in [`day02/bench/results.json`](../../day02/bench/results.json)). Points are scored separately within each set.

| Implementation | Baseline total, µs | Optimized total, µs | Speed-up | Parse | Part 1 | Part 2 | Peak RSS, MB (baseline → optimized) | Day points (baseline → optimized) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| C# (AOT) | 12.44 | 0.241 | **51.6×** (−98%) | 175.3× | 17.2× | 4.8× | 3.5 → 3.7 | 0 → 0 |
| C# (JIT) | 8.13 | 0.260 | **31.3×** (−97%) | 69.7× | 29.2× | 6.7× | 27.0 → 26.1 | −1 → −1 |
| C++ | 3.57 | 0.189 | **18.9×** (−95%) | 31.4× | 22.3× | 7.6× | 3.6 → 3.7 | 0 → +0.75 |
| Go | 7.71 | 1.85 | **4.2×** (−76%) | 7.3× | 4.6× | 0.8× | 2.1 → 1.9 | +0.5 → +1 |
| Rust | 1.88 | 0.207 | **9.1×** (−89%) | 10.3× | 17.2× | 5.1× | 2.1 → 2.0 | +1.5 → +0.25 |
| Python | 102.9 | 9.38 | **11.0×** (−91%) | 22.7× | 10.7× | 8.4× | 8.6 → 8.2 | −1 → −0.75 |
| Haskell | 56.62 | 8.43 | **6.7×** (−85%) | 14.2× | 3.8× | 4.5× | 4.3 → 3.9 | 0 → −0.25 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.
**Ghosts:** the translucent bar behind each solid bar is the same language's *baseline* result (idiomatic set, [`day02`](../../day02/README.md)); the label shows the optimized value and its change vs the baseline.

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
    title "Optimized day 2: speed (scored), parse+P1+P2 median (µs)"
    x-axis ["C# (AOT) 0.24 (−98%)", "C# (JIT) 0.26 (−97%)", "C++ 0.19 (−95%)", "Go 1.85 (−76%)", "Rust 0.21 (−89%)", "Python 9.38 (−91%)", "Haskell 8.43 (−85%)"]
    y-axis "time, µs" 0 --> 200
    bar [12.4, 8.13, -200, 7.71, 1.88, -200, 56.6]
    bar [-200, -200, 3.57, -200, -200, -200, -200]
    bar [-200, -200, -200, -200, -200, 102.9, -200]
    bar [0.24, 0.26, -200, 1.85, 0.21, -200, 8.43]
    bar [-200, -200, 0.19, -200, -200, -200, -200]
    bar [-200, -200, -200, -200, -200, 9.38, -200]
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
    title "Optimized day 2: parse, in-process median (µs)"
    x-axis ["C# (AOT) 0.062 (−99%)", "C# (JIT) 0.08 (−99%)", "C++ 0.059 (−97%)", "Go 0.81 (−86%)", "Rust 0.055 (−90%)", "Python 1 (−96%)", "Haskell 2.08 (−93%)"]
    y-axis "time, µs" 0 --> 40
    bar [10.9, 5.58, 1.85, 5.87, -40, 22.7, -40]
    bar [-40, -40, -40, -40, 0.56, -40, -40]
    bar [-40, -40, -40, -40, -40, -40, 29.6]
    bar [0.062, 0.08, 0.059, 0.81, -40, 1.0, -40]
    bar [-40, -40, -40, -40, 0.055, -40, -40]
    bar [-40, -40, -40, -40, -40, -40, 2.08]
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
    title "Optimized day 2: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 0.057 (−94%)", "C# (JIT) 0.06 (−97%)", "C++ 0.05 (−96%)", "Go 0.27 (−78%)", "Rust 0.044 (−94%)", "Python 4.31 (−91%)", "Haskell 1.85 (−74%)"]
    y-axis "time, µs" 0 --> 60
    bar [0.98, 1.75, 1.12, 1.24, -60, -60, 7.0]
    bar [-60, -60, -60, -60, 0.76, -60, -60]
    bar [-60, -60, -60, -60, -60, 46.2, -60]
    bar [0.057, 0.06, 0.05, 0.27, -60, -60, 1.85]
    bar [-60, -60, -60, -60, 0.044, -60, -60]
    bar [-60, -60, -60, -60, -60, 4.31, -60]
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
    title "Optimized day 2: part 2, in-process median (µs)"
    x-axis ["C# (AOT) 0.12 (−79%)", "C# (JIT) 0.12 (−85%)", "C++ 0.08 (−87%)", "Go 0.77 (+29%)", "Rust 0.11 (−81%)", "Python 4.07 (−88%)", "Haskell 4.5 (−78%)"]
    y-axis "time, µs" 0 --> 40
    bar [0.59, 0.81, -40, 0.6, 0.56, 34.1, -40]
    bar [-40, -40, 0.61, -40, -40, -40, -40]
    bar [-40, -40, -40, -40, -40, -40, 20.1]
    bar [0.12, 0.12, -40, 0.77, 0.11, 4.07, -40]
    bar [-40, -40, 0.08, -40, -40, -40, -40]
    bar [-40, -40, -40, -40, -40, -40, 4.5]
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
    title "Optimized day 2: whole process, mean (ms)"
    x-axis ["C# (AOT) 1.55 (−12%)", "C# (JIT) 25.2 (−21%)", "C++ 0.97 (−16%)", "Go 1.06 (−13%)", "Rust 0.56 (−19%)", "Python 6.93 (−39%)", "Haskell 1.18 (−27%)"]
    y-axis "time, ms" 0 --> 40
    bar [1.77, -40, 1.15, 1.21, -40, 11.4, 1.62]
    bar [-40, -40, -40, -40, 0.68, -40, -40]
    bar [-40, 31.9, -40, -40, -40, -40, -40]
    bar [1.55, -40, 0.97, 1.06, -40, 6.93, 1.18]
    bar [-40, -40, -40, -40, 0.56, -40, -40]
    bar [-40, 25.2, -40, -40, -40, -40, -40]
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
    title "Optimized day 2: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.7 (+5%)", "C# (JIT) 26.1 (−4%)", "C++ 3.7 (+3%)", "Go 1.9 (−6%)", "Rust 2 (−3%)", "Python 8.2 (−4%)", "Haskell 3.9 (−9%)"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [3.5, -40, 3.6, -40, 2.1, 8.6, 4.3]
    bar [-40, -40, -40, 2.1, -40, -40, -40]
    bar [-40, 27.0, -40, -40, -40, -40, -40]
    bar [3.7, -40, 3.7, -40, 2.0, 8.2, 3.9]
    bar [-40, -40, -40, 1.9, -40, -40, -40]
    bar [-40, 26.1, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [optimized leaderboard in the root README](../../README.md#optimized-leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 0.241 | 0 | 0 | 0 | **0** | 3.7 | **0** | **0** |
| C# (JIT) | 0.260 | 0 | 0 | 0 | **0** | 26.1 | **−1** | **−1** |
| C++ | 0.189 | 0 | +0.25 | +0.5 | **+0.75** | 3.7 | **0** | **+0.75** |
| Go | 1.85 | 0 | 0 | 0 | **0** | 1.9 | **+1** | **+1** |
| Rust | 0.207 | +0.25 | 0 | 0 | **+0.25** | 2.0 | **0** | **+0.25** |
| Python | 9.38 | −0.25 | 0 | −0.5 | **−0.75** | 8.2 | **0** | **−0.75** |
| Haskell | 8.43 | 0 | −0.25 | 0 | **−0.25** | 3.9 | **0** | **−0.25** |

<!-- BENCH:END -->
