# Optimized day 8: Word Pass

[Puzzle page](https://adventofcode.com/2026/day/8) · Baseline (idiomatic) solutions and the problem statement in
my own words: [`day08`](../../day08/README.md) · Rules and build flags of the optimized set:
[`optimized/README.md`](../README.md)

## Where the baseline spends its time

Everything is tiny already: the baseline follows the copies back letter by letter – 16 password letters × 3–6 hops,
each hop with a square root – and totals 1.2–1.8 µs in the compiled languages (C++ 1.19, Go 1.35, C# AOT 1.64,
Rust 1.67, C# JIT 1.76), Haskell 5.1 µs, Python 52.8 µs. Part 2 costs twice part 1 (more hops for the 10¹⁴ shift).

## Optimizations

1. **Map ranges, not letters.** A run of consecutive positions inside one step's block is a copy of a run of
   consecutive source positions, read backwards. So the whole password range is mapped at once: split it at block
   boundaries (rarely needed: blocks are ~55 letters long in part 1 and ~1.4·10⁷ in part 2), map each piece to its
   reversed source range and recurse until the range lies inside the seed, where it is copied. That is about one
   hop chain (one square root per hop) for all 16 letters instead of 16 chains. Part 2: C++ 0.75 → 0.13 µs,
   Rust 1.03 → 0.16 µs.
2. **A grown prefix on the stack.** The seed is first extended by whole steps while it stays ≤ 64 letters, so the
   many short blocks near the start never need a hop of their own.
3. **Zero-copy parse.** The seed is a view into the input bytes (inline in Rust), numbers parsed directly from bytes:
   parse C# AOT 0.43 → 0.07 µs, Haskell 3.2 → 0.12 µs.

### Per language

| Variant | Parse | Part 1 / Part 2 | Total (baseline → optimized) |
|---|---|---|---|
| C++ | `string_view` slices, `from_chars` | range mapping into one output buffer (forwards/backwards) | 1.19 → 0.31 µs (3.9×) |
| Rust | seed inline (no allocation) | same | 1.67 → 0.39 µs (4.2×) |
| C# (AOT / JIT) | seed as a slice of the input bytes, nothing allocated | same, `string.Create` | AOT 1.64 → 0.36 µs (4.6×), JIT 1.76 → 0.39 µs (4.5×) |
| Go | seed as a view into the input bytes | same, stack prefix | 1.35 → 0.42 µs (3.2×) |
| Python | byte slicing | same idea with string slicing and `[::-1]` | 52.8 → 7.1 µs (7.4×) |
| Haskell | slice of the strict `ByteString` instead of a boxed `Char` array | same, writes straight into one buffer | 5.07 → 0.58 µs (8.7×) |

### What did not work / limits

* At 0.3–0.4 µs per run the compiled variants differ by less than 0.1 µs, i.e. close to the harness's clock
  overhead; further tuning would not be measurable. The whole-process time (≈1 ms) is all start-up.

## Correctness

All seven variants print the same answers as the baseline (`scripts/run.sh -O 8` → `AGREE`); the puzzle examples are
kept as tests, plus a letter-by-letter comparison with the brute-force-built string over many positions and seeds.

The generated table below has the speed-up of every phase; the charts draw each language's baseline result as a
translucent ghost bar behind the solid optimized bar.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-08T09:59:13+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.18.66+.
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
| C# (AOT) | 0.068 | 0.132 | 0.159 | 0.359 | 1.43 ± 0.52 | 1.03 | 3.5 |
| C# (JIT) | 0.057 | 0.154 | 0.181 | 0.392 | 24.02 ± 2.21 | 21.20 | 25.9 |
| C++ | 0.052 | 0.120 | 0.134 | 0.306 | 1.00 ± 0.15 | 0.72 | 3.7 |
| Go | 0.102 | 0.151 | 0.164 | 0.417 | 1.11 ± 0.46 | 0.72 | 1.9 |
| Rust | 0.090 | 0.146 | 0.158 | 0.394 | 0.58 ± 0.17 | 0.36 | 2.0 |
| Python | 0.748 | 2.82 | 3.57 | 7.13 | 7.59 ± 0.89 | 6.42 | 8.4 |
| Haskell | 0.124 | 0.224 | 0.233 | 0.581 | 1.25 ± 0.26 | 0.77 | 4.0 |

### Optimized vs baseline

Speed-up = baseline time / optimized time of the same language (same machine, same protocol; the baseline numbers are those in [`day08/bench/results.json`](../../day08/bench/results.json)). Points are scored separately within each set.

| Implementation | Baseline total, µs | Optimized total, µs | Speed-up | Parse | Part 1 | Part 2 | Peak RSS, MB (baseline → optimized) | Day points (baseline → optimized) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| C# (AOT) | 1.64 | 0.359 | **4.6×** (−78%) | 6.3× | 3.1× | 5.1× | 3.9 → 3.5 | 0 → 0 |
| C# (JIT) | 1.76 | 0.392 | **4.5×** (−78%) | 5.9× | 3.1× | 5.3× | 26.5 → 25.9 | −1 → −1 |
| C++ | 1.19 | 0.306 | **3.9×** (−74%) | 1.7× | 3.0× | 5.6× | 3.7 → 3.7 | +1 → +1 |
| Go | 1.35 | 0.417 | **3.2×** (−69%) | 1.3× | 2.8× | 4.9× | 2.1 → 1.9 | 0 → +1 |
| Rust | 1.67 | 0.394 | **4.2×** (−76%) | 1.5× | 3.5× | 6.5× | 2.0 → 2.0 | +1 → 0 |
| Python | 52.84 | 7.13 | **7.4×** (−87%) | 2.5× | 5.9× | 9.7× | 12.2 → 8.4 | −1 → −1 |
| Haskell | 5.07 | 0.581 | **8.7×** (−89%) | 25.8× | 3.1× | 5.0× | 4.0 → 4.0 | 0 → 0 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.
**Ghosts:** the translucent bar behind each solid bar is the same language's *baseline* result (idiomatic set, [`day08`](../../day08/README.md)); the label shows the optimized value and its change vs the baseline.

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
    title "Optimized day 8: speed (scored), parse+P1+P2 median (µs)"
    x-axis ["C# (AOT) 0.36 (−78%)", "C# (JIT) 0.39 (−78%)", "C++ 0.31 (−74%)", "Go 0.42 (−69%)", "Rust 0.39 (−76%)", "Python 7.13 (−87%)", "Haskell 0.58 (−89%)"]
    y-axis "time, µs" 0 --> 70
    bar [1.64, 1.76, -70, 1.35, 1.67, -70, 5.07]
    bar [-70, -70, 1.19, -70, -70, -70, -70]
    bar [-70, -70, -70, -70, -70, 52.8, -70]
    bar [0.36, 0.39, -70, 0.42, 0.39, -70, 0.58]
    bar [-70, -70, 0.31, -70, -70, -70, -70]
    bar [-70, -70, -70, -70, -70, 7.13, -70]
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
    title "Optimized day 8: parse, in-process median (µs)"
    x-axis ["C# (AOT) 0.068 (−84%)", "C# (JIT) 0.057 (−83%)", "C++ 0.052 (−41%)", "Go 0.1 (−22%)", "Rust 0.09 (−31%)", "Python 0.75 (−59%)", "Haskell 0.12 (−96%)"]
    y-axis "time, µs" 0 --> 4
    bar [0.43, 0.34, -4, 0.13, 0.13, -4, 3.2]
    bar [-4, -4, 0.088, -4, -4, -4, -4]
    bar [-4, -4, -4, -4, -4, 1.83, -4]
    bar [0.068, 0.057, -4, 0.1, 0.09, -4, 0.12]
    bar [-4, -4, 0.052, -4, -4, -4, -4]
    bar [-4, -4, -4, -4, -4, 0.75, -4]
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
    title "Optimized day 8: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 0.13 (−67%)", "C# (JIT) 0.15 (−68%)", "C++ 0.12 (−67%)", "Go 0.15 (−64%)", "Rust 0.15 (−71%)", "Python 2.82 (−83%)", "Haskell 0.22 (−68%)"]
    y-axis "time, µs" 0 --> 20
    bar [0.4, 0.47, -20, 0.42, 0.51, -20, 0.69]
    bar [-20, -20, 0.36, -20, -20, -20, -20]
    bar [-20, -20, -20, -20, -20, 16.5, -20]
    bar [0.13, 0.15, -20, 0.15, 0.15, -20, 0.22]
    bar [-20, -20, 0.12, -20, -20, -20, -20]
    bar [-20, -20, -20, -20, -20, 2.82, -20]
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
    title "Optimized day 8: part 2, in-process median (µs)"
    x-axis ["C# (AOT) 0.16 (−80%)", "C# (JIT) 0.18 (−81%)", "C++ 0.13 (−82%)", "Go 0.16 (−80%)", "Rust 0.16 (−85%)", "Python 3.57 (−90%)", "Haskell 0.23 (−80%)"]
    y-axis "time, µs" 0 --> 40
    bar [0.81, 0.95, -40, 0.8, 1.03, -40, 1.18]
    bar [-40, -40, 0.75, -40, -40, -40, -40]
    bar [-40, -40, -40, -40, -40, 34.5, -40]
    bar [0.16, 0.18, -40, 0.16, 0.16, -40, 0.23]
    bar [-40, -40, 0.13, -40, -40, -40, -40]
    bar [-40, -40, -40, -40, -40, 3.57, -40]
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
    title "Optimized day 8: whole process, mean (ms)"
    x-axis ["C# (AOT) 1.43 (−13%)", "C# (JIT) 24 (−10%)", "C++ 1 (−6%)", "Go 1.11 (−3%)", "Rust 0.58 (−7%)", "Python 7.59 (−71%)", "Haskell 1.25 (−2%)"]
    y-axis "time, ms" 0 --> 40
    bar [1.64, -40, 1.06, 1.15, -40, 26.4, 1.27]
    bar [-40, -40, -40, -40, 0.63, -40, -40]
    bar [-40, 26.6, -40, -40, -40, -40, -40]
    bar [1.43, -40, 1.0, 1.11, -40, 7.59, 1.25]
    bar [-40, -40, -40, -40, 0.58, -40, -40]
    bar [-40, 24.0, -40, -40, -40, -40, -40]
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
    title "Optimized day 8: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.5 (−10%)", "C# (JIT) 25.9 (−2%)", "C++ 3.7 (−1%)", "Go 1.9 (−7%)", "Rust 2 (−0%)", "Python 8.4 (−31%)", "Haskell 4 (+0%)"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [3.9, -40, 3.7, -40, 2.0, 12.2, 4.0]
    bar [-40, -40, -40, 2.1, -40, -40, -40]
    bar [-40, 26.5, -40, -40, -40, -40, -40]
    bar [3.5, -40, 3.7, -40, 2.0, 8.4, 4.0]
    bar [-40, -40, -40, 1.9, -40, -40, -40]
    bar [-40, 25.9, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [optimized leaderboard in the root README](../../README.md#optimized-leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 0.359 | 0 | 0 | 0 | **0** | 3.5 | **0** | **0** |
| C# (JIT) | 0.392 | 0 | 0 | 0 | **0** | 25.9 | **−1** | **−1** |
| C++ | 0.306 | +0.25 | +0.25 | +0.5 | **+1** | 3.7 | **0** | **+1** |
| Go | 0.417 | 0 | 0 | 0 | **0** | 1.9 | **+1** | **+1** |
| Rust | 0.394 | 0 | 0 | 0 | **0** | 2.0 | **0** | **0** |
| Python | 7.13 | −0.25 | −0.25 | −0.5 | **−1** | 8.4 | **0** | **−1** |
| Haskell | 0.581 | 0 | 0 | 0 | **0** | 4.0 | **0** | **0** |

<!-- BENCH:END -->
