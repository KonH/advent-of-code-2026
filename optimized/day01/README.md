# Optimized day 1: Dusty Shed

[Puzzle page](https://adventofcode.com/2026/day/1) · Baseline (idiomatic) solutions and the problem statement in
my own words: [`day01`](../../day01/README.md) · Rules and build flags of the optimized set:
[`optimized/README.md`](../README.md)

## Where the baseline spends its time

The input is 2 010 three-digit IDs (8 040 bytes, about 500 distinct values). The baseline tokenises the text into
integers, counts them in a hash map (`Dictionary`, `unordered_map`, `map`, `HashMap`, `Counter`, `Data.Map`) and
sorts the distinct IDs by count – once per part. In-process totals (parse + part 1 + part 2): C++ 49.5 µs,
Rust 96 µs, C# JIT 101 µs, C# AOT 142 µs, Go 312 µs, Python 468 µs, Haskell 1 830 µs. Parsing is a third of the
time in the compiled languages; each part pays again for walking a hash map and sorting ~500 entries. Haskell
spends 1.3 ms just in `lines`/`read` on a `String`.

## Optimizations

1. **Fused parse + count into a dense histogram** – IDs are small non-negative integers, so `counts[id]` (an
   array, grown on demand) replaces the hash map, and parsing *is* counting. Parse: C++ 9.0 → 0.82 µs,
   Rust 13.6 → 1.6 µs, C# AOT 70 → 1.8 µs, Go 29 → 4.7 µs, Haskell 1 300 → 6.9 µs.
2. **Fixed-width fast path** – the real file is a sequence of 4-byte records `ddd\n`. C++, Rust and C# validate and
   convert 8 records (32 bytes) per AVX2 step (subtract `'0'`, check the newline lanes, multiply-add with weights
   100/10/1) and bump the histogram; anything that does not match the layout falls back to a general scanner of
   whitespace-separated numbers.
3. **Top three without sorting** – each part is one linear scan over the histogram that keeps the current top three
   in registers and only does scalar work when a count can enter it (C++ and C# compare 16 counts at once
   against the current third-best with AVX-512). Part 1 / part 2: C++ 20 → 0.08 µs, Rust 41 → 0.14 µs, Go 142 → 0.46 µs.

### Per language

| Variant | Parse | Parts 1 & 2 | Notes |
|---|---|---|---|
| C++ | AVX2 record conversion → `counts[id]++` | AVX-512 top-3 scan (16 counts per compare) | 49.5 → 0.99 µs total (50×) |
| Rust | same as C++ (`std::arch`, scalar fallback behind `cfg(target_feature)`) | chunked top-3 scan | 96 → 1.9 µs (51×) |
| C# (AOT / JIT) | `Vector256` record conversion, `Span`s, no LINQ | `Vector512` compare of 16 counts against the third-best | AOT 142 → 2.2 µs (64×), JIT 101 → 2.2 µs (46×) |
| Go | fixed-width fast path, scalar | linear top-3 scan | 312 → 5.6 µs (56×) |
| Python | `array('I', data)` reinterprets each `ddd\n` record as one 32-bit word, `Counter` counts the words in C – no tokenising, no `int()` | `sorted(counts.values())` (C sort of ~500 ints) gives the three best counts; the few IDs that can reach the top three are found with `list.count` / `list.index` (C scans) and only those are decoded | 468 → 140 µs (3.3×); parts 182 → 19 µs each |
| Haskell | one pass over the strict `ByteString` with `unsafeIndex` fills an unboxed `STUArray` histogram | one strict loop over the `UArray` keeping the top three | 1 830 → 8.7 µs (211×) |

### What did not work / limits

* **Python parse stays at ~100 µs** – the baseline's `Counter` was already the bottleneck, and the standard library
  has no C-level histogram (`bincount`) for small integers: hashing 2 010 objects in `Counter` is the floor.
  Reinterpreting the records as machine words removes tokenising and `int()` but not the counting itself.
* Ties at the boundary of the top three are handled exactly (smaller ID first) in every variant; there is no tie on
  the real input, but the fast scans must still fall back to the exact rule when a count equals the third-best.

## Correctness

All seven variants print the same answers as the baseline (`scripts/run.sh -O 1` → `AGREE`); the puzzle example is
kept as a test in every language, plus checks that the fixed-width fast path and the general parser (other
layouts, multi-digit IDs) agree.

The generated table below has the speed-up of every phase; the charts draw each language's baseline result as a
translucent ghost bar behind the solid optimized bar.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-08T09:54:23+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.18.66+.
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
| C# (AOT) | 1.84 | 0.153 | 0.221 | 2.21 | 1.49 ± 0.34 | 1.07 | 3.7 |
| C# (JIT) | 1.96 | 0.104 | 0.110 | 2.18 | 25.51 ± 1.87 | 23.46 | 26.4 |
| C++ | 0.822 | 0.081 | 0.084 | 0.987 | 0.98 ± 0.19 | 0.71 | 3.7 |
| Go | 4.71 | 0.456 | 0.457 | 5.62 | 1.09 ± 0.22 | 0.74 | 1.9 |
| Rust | 1.59 | 0.141 | 0.171 | 1.90 | 0.60 ± 0.14 | 0.36 | 2.1 |
| Python | 101.6 | 19.32 | 19.43 | 140.3 | 9.85 ± 1.39 | 8.64 | 9.5 |
| Haskell | 6.86 | 0.446 | 1.38 | 8.68 | 1.15 ± 0.26 | 0.75 | 4.0 |

### Optimized vs baseline

Speed-up = baseline time / optimized time of the same language (same machine, same protocol; the baseline numbers are those in [`day01/bench/results.json`](../../day01/bench/results.json)). Points are scored separately within each set.

| Implementation | Baseline total, µs | Optimized total, µs | Speed-up | Parse | Part 1 | Part 2 | Peak RSS, MB (baseline → optimized) | Day points (baseline → optimized) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| C# (AOT) | 141.7 | 2.21 | **64.0×** (−98%) | 38.3× | 244.1× | 154.0× | 4.1 → 3.7 | 0 → 0 |
| C# (JIT) | 100.7 | 2.18 | **46.3×** (−98%) | 26.1× | 260.4× | 204.2× | 27.9 → 26.4 | −1 → −1 |
| C++ | 49.47 | 0.987 | **50.1×** (−98%) | 10.9× | 248.9× | 241.8× | 3.7 → 3.7 | +1 → +1 |
| Go | 311.6 | 5.62 | **55.5×** (−98%) | 6.2× | 310.6× | 308.3× | 2.3 → 1.9 | 0 → +1 |
| Rust | 96.09 | 1.90 | **50.5×** (−98%) | 8.5× | 292.8× | 241.2× | 2.1 → 2.1 | +1 → 0 |
| Python | 468.4 | 140.3 | **3.3×** (−70%) | 1.0× | 9.4× | 9.3× | 9.6 → 9.5 | 0 → −1 |
| Haskell | 1832.5 | 8.68 | **211.0×** (−99.5%) | 188.9× | 615.9× | 190.3× | 8.4 → 4.0 | −1 → 0 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.
**Ghosts:** the translucent bar behind each solid bar is the same language's *baseline* result (idiomatic set, [`day01`](../../day01/README.md)); the label shows the optimized value and its change vs the baseline.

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
    title "Optimized day 1: speed (scored), parse+P1+P2 median (µs)"
    x-axis ["C# (AOT) 2.21 (−98%)", "C# (JIT) 2.18 (−98%)", "C++ 0.99 (−98%)", "Go 5.62 (−98%)", "Rust 1.9 (−98%)", "Python 140.3 (−70%)", "Haskell 8.68 (−99.5%)"]
    y-axis "time, µs" 0 --> 3000
    bar [141.7, 100.7, -3000, 311.6, 96.1, -3000, 1832.5]
    bar [-3000, -3000, 49.5, -3000, -3000, -3000, -3000]
    bar [-3000, -3000, -3000, -3000, -3000, 468.4, -3000]
    bar [2.21, 2.18, -3000, 5.62, 1.9, -3000, 8.68]
    bar [-3000, -3000, 0.99, -3000, -3000, -3000, -3000]
    bar [-3000, -3000, -3000, -3000, -3000, 140.3, -3000]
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
    title "Optimized day 1: parse, in-process median (µs)"
    x-axis ["C# (AOT) 1.84 (−97%)", "C# (JIT) 1.96 (−96%)", "C++ 0.82 (−91%)", "Go 4.71 (−84%)", "Rust 1.59 (−88%)", "Python 101.6 (−3%)", "Haskell 6.86 (−99%)"]
    y-axis "time, µs" 0 --> 2000
    bar [70.3, 51.2, -2000, 29.1, 13.6, -2000, 1296.0]
    bar [-2000, -2000, 9.0, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 105.0, -2000]
    bar [1.84, 1.96, -2000, 4.71, 1.59, -2000, 6.86]
    bar [-2000, -2000, 0.82, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 101.6, -2000]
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
    title "Optimized day 1: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 0.15 (−99.6%)", "C# (JIT) 0.1 (−99.6%)", "C++ 0.081 (−99.6%)", "Go 0.46 (−99.7%)", "Rust 0.14 (−99.7%)", "Python 19.3 (−89%)", "Haskell 0.45 (−99.8%)"]
    y-axis "time, µs" 0 --> 400
    bar [37.3, 27.1, -400, 141.6, 41.3, -400, 274.7]
    bar [-400, -400, 20.2, -400, -400, -400, -400]
    bar [-400, -400, -400, -400, -400, 181.9, -400]
    bar [0.15, 0.1, -400, 0.46, 0.14, -400, 0.45]
    bar [-400, -400, 0.081, -400, -400, -400, -400]
    bar [-400, -400, -400, -400, -400, 19.3, -400]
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
    title "Optimized day 1: part 2, in-process median (µs)"
    x-axis ["C# (AOT) 0.22 (−99%)", "C# (JIT) 0.11 (−99.5%)", "C++ 0.084 (−99.6%)", "Go 0.46 (−99.7%)", "Rust 0.17 (−99.6%)", "Python 19.4 (−89%)", "Haskell 1.38 (−99%)"]
    y-axis "time, µs" 0 --> 400
    bar [34.0, 22.5, -400, 140.9, 41.3, -400, 261.7]
    bar [-400, -400, 20.3, -400, -400, -400, -400]
    bar [-400, -400, -400, -400, -400, 181.6, -400]
    bar [0.22, 0.11, -400, 0.46, 0.17, -400, 1.38]
    bar [-400, -400, 0.084, -400, -400, -400, -400]
    bar [-400, -400, -400, -400, -400, 19.4, -400]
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
    title "Optimized day 1: whole process, mean (ms)"
    x-axis ["C# (AOT) 1.49 (−32%)", "C# (JIT) 25.5 (−37%)", "C++ 0.98 (−18%)", "Go 1.09 (−39%)", "Rust 0.6 (−31%)", "Python 9.85 (−31%)", "Haskell 1.15 (−81%)"]
    y-axis "time, ms" 0 --> 50
    bar [2.18, -50, 1.2, 1.8, -50, 14.3, 5.94]
    bar [-50, -50, -50, -50, 0.86, -50, -50]
    bar [-50, 40.2, -50, -50, -50, -50, -50]
    bar [1.49, -50, 0.98, 1.09, -50, 9.85, 1.15]
    bar [-50, -50, -50, -50, 0.6, -50, -50]
    bar [-50, 25.5, -50, -50, -50, -50, -50]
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
    title "Optimized day 1: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.7 (−10%)", "C# (JIT) 26.4 (−5%)", "C++ 3.7 (−1%)", "Go 1.9 (−16%)", "Rust 2.1 (−4%)", "Python 9.5 (−2%)", "Haskell 4 (−53%)"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [4.1, -40, 3.7, -40, 2.1, 9.6, 8.4]
    bar [-40, -40, -40, 2.3, -40, -40, -40]
    bar [-40, 27.9, -40, -40, -40, -40, -40]
    bar [3.7, -40, 3.7, -40, 2.1, 9.5, 4.0]
    bar [-40, -40, -40, 1.9, -40, -40, -40]
    bar [-40, 26.4, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [optimized leaderboard in the root README](../../README.md#optimized-leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 2.21 | 0 | 0 | 0 | **0** | 3.7 | **0** | **0** |
| C# (JIT) | 2.18 | 0 | 0 | 0 | **0** | 26.4 | **−1** | **−1** |
| C++ | 0.987 | +0.25 | +0.25 | +0.5 | **+1** | 3.7 | **0** | **+1** |
| Go | 5.62 | 0 | 0 | 0 | **0** | 1.9 | **+1** | **+1** |
| Rust | 1.90 | 0 | 0 | 0 | **0** | 2.1 | **0** | **0** |
| Python | 140.3 | −0.25 | −0.25 | −0.5 | **−1** | 9.5 | **0** | **−1** |
| Haskell | 8.68 | 0 | 0 | 0 | **0** | 4.0 | **0** | **0** |

<!-- BENCH:END -->
