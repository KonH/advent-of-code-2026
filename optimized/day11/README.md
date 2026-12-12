# Optimized day 11: Sprawling Warehouse

[Puzzle page](https://adventofcode.com/2026/day/11) · Baseline (idiomatic) solutions and the problem statement in
my own words: [`day11`](../../day11/README.md) · Rules and build flags of the optimized set:
[`optimized/README.md`](../README.md)

## Where the baseline spends its time

From `day11/bench/results.json` (in-process medians). **Part 2 is everything:** 7.5 ms Rust, 14.8 ms C++,
16.3 ms C# JIT, 22.7 ms Go, 26.2 ms C# AOT, 162 ms Haskell, 202 ms Python – more than 99.8 % of every language's
total. The baseline walks the 185-line program backwards and, after **every** instruction, sorts the whole list of
intervals and merges overlapping or adjacent ones. The list grows to about 120 thousand intervals, so the work is
the sum of `k log k` over all steps, plus a freshly allocated list per step (Haskell: immutable lists rebuilt each
step; Python: tuples and `sorted`). Part 1 is one pass over 185 lines (1.3–2.5 µs compiled, 5 µs Haskell, 19 µs
Python); parse is 16–46 µs in C++/Rust/Go/C# and 0.11 / 0.72 ms in Python / Haskell (`String`-based `words`/`read`).

## Optimizations

Shared by all languages (numbers are the final in-process medians, baseline → optimized):

1. **No sorting at all.** The interval list is kept sorted, disjoint and non-adjacent as an invariant, and every
   backward step preserves it in linear time:
   * an unconditional add shifts every interval (order unchanged);
   * an unconditional reflection `v → X - v` maps `[lo, hi]` to `[X - hi, X - lo]` and reverses the order;
   * a conditional instruction splits the value line at `Y`. The preimages from the "taken" side and the untouched
     originals from the "skipped" side each stay ordered and lie on opposite sides of `Y`, so they are written one
     after the other, and only the single junction can become adjacent (merged there). Part 2: C++ 14 780 → 400 µs,
     Rust 7 553 → 413 µs, Haskell 162 099 → 1 462 µs.
2. **Binary search instead of scanning.** Only the part of the list that falls into the taken or skipped region is
   read; the rest is cut off with a binary search for the boundary, and an untouched stretch is copied in one block.
3. **Fused unconditional runs.** Consecutive unconditional instructions are composed during parsing into a single
   shift or reflection, which shortens the program that has to be walked backwards.
4. **Two reused buffers.** Lists are double-buffered (structure-of-arrays in Haskell/Python, arrays of pairs
   elsewhere); the capacity is kept between iterations, so nothing is allocated or zero-filled in the hot loop.
5. **Parse from raw bytes** with a small scanner (no lines, no `String`); if the text does not follow the exact
   grammar, the baseline's general sort-and-merge algorithm is used instead, so unusual input is still correct.

### Per language

| Variant | Parse | Part 1 | Part 2 | Notes |
|---|---|---|---|---|
| C++ | byte scanner into a `vector` | plain loop | two scratch `vector`s, `memcpy` of untouched stretches, binary search | `-O3 -march=native -flto`; fastest total (406 µs) |
| Rust | byte scanner | plain loop | same design | `target-cpu=native`, fat LTO, `panic = "abort"`; fastest parse (5.4 µs) and 2nd-best total |
| C# (AOT / JIT) | `ReadOnlySpan<byte>` scanner | plain loop | same; thread-static reused buffers | AOT 535 µs vs JIT 606 µs in-process; whole process 3.2 ms vs 34 ms |
| Go | byte scanner | plain loop | same; 2 × 2¹⁸ reused scratch slices | `GOAMD64=v3` |
| Python | `bytes.split()` tokens, strict grammar check | plain loop | two parallel lists (`los`, `his`), `bisect`, list slicing and comprehensions run in C | `python3 -S`; 6.5×. Parse is 23 % *slower* than the baseline (strict grammar check plus step fusion) |
| Haskell | strict `ByteString`, `BS.words` / `readInt` | strict fold | `STUArray` pairs with `unsafeRead`/`unsafeWrite`, in-place shift and reflection, binary search | 108×; the largest relative gain because the baseline rebuilt immutable lists |

### What did not work / limits

* The speed-up is capped by the size of the interval list itself: the final list has about 120 thousand intervals
  and each of the ~100 conditional steps still has to write the part of the list that changes, so part 2 stays in
  the 0.4–0.6 ms range for compiled languages, which is dominated by writing those lists.
* Python's gain is small (6.5×) because the remaining cost is the Python-level loop over steps and the slicing of
  lists with a hundred thousand elements; there is no whole-list vectorisation available in the standard library.
* The merge at the junction is the only place where adjacency can arise; this relies on both streams already being
  sorted and disjoint, which holds for any program of this grammar. Programs outside the grammar take the general path.

## Correctness

All seven variants print the same answers as the baseline (`scripts/run.sh -O 11` → `AGREE`, identical to the
accepted baseline answers). The puzzle examples are kept as tests (the snippets from the statement, part 1, part 2,
and the full list of 40 matching locations), plus randomised comparisons of short random programs against running the program forward for every start value
in a window (and, where the test suite has it, against the baseline's sort-and-merge algorithm), and an input with
unusual spacing / a forced run of the general path for the fallback.

Speed-up summary (generated table below): Haskell 107.8×, C# AOT 49.0×, Go 42.3×, C++ 36.4×, C# JIT 26.9×, Rust
18.1×, Python 6.5×. The charts draw each language's baseline result as a translucent ghost bar behind the solid
optimized bar.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-12T08:51:52+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.115+.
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
| C# (AOT) | 26.82 | 0.457 | 507.3 | 534.6 | 3.23 ± 0.53 | 2.83 | 7.2 |
| C# (JIT) | 22.44 | 0.320 | 583.7 | 606.4 | 34.05 ± 1.42 | 32.24 | 31.3 |
| C++ | 6.46 | 0.282 | 399.6 | 406.4 | 3.90 ± 0.33 | 3.70 | 11.3 |
| Go | 18.55 | 0.342 | 518.3 | 537.2 | 3.28 ± 0.36 | 2.87 | 6.2 |
| Rust | 5.39 | 0.283 | 412.7 | 418.4 | 3.86 ± 0.23 | 3.74 | 9.9 |
| Python | 135.6 | 17.69 | 30662.0 | 30815.3 | 41.50 ± 2.38 | 39.92 | 33.1 |
| Haskell | 47.87 | 1.09 | 1461.5 | 1510.5 | 6.29 ± 0.48 | 5.98 | 15.7 |

### Optimized vs baseline

Speed-up = baseline time / optimized time of the same language (same machine, same protocol; the baseline numbers are those in [`day11/bench/results.json`](../../day11/bench/results.json)). Points are scored separately within each set.

| Implementation | Baseline total, µs | Optimized total, µs | Speed-up | Parse | Part 1 | Part 2 | Peak RSS, MB (baseline → optimized) | Day points (baseline → optimized) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| C# (AOT) | 26217.7 | 534.6 | **49.0×** (−98%) | 1.7× | 3.1× | 51.6× | 15.3 → 7.2 | 0 → 0 |
| C# (JIT) | 16321.9 | 606.4 | **26.9×** (−96%) | 2.1× | 7.8× | 27.9× | 40.3 → 31.3 | 0 → 0 |
| C++ | 14797.4 | 406.4 | **36.4×** (−97%) | 2.5× | 4.9× | 37.0× | 7.3 → 11.3 | 0 → +1 |
| Go | 22745.0 | 537.2 | **42.3×** (−98%) | 2.5× | 3.7× | 43.8× | 13.1 → 6.2 | +0.25 → +1 |
| Rust | 7589.2 | 418.4 | **18.1×** (−94%) | 6.5× | 5.2× | 18.3× | 5.9 → 9.9 | +1.75 → 0 |
| Python | 201721.1 | 30815.3 | **6.5×** (−85%) | 0.8× | 1.1× | 6.6× | 54.7 → 33.1 | −2 → −2 |
| Haskell | 162823.6 | 1510.5 | **107.8×** (−99%) | 15.0× | 4.6× | 110.9× | 46.8 → 15.7 | 0 → 0 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.
**Ghosts:** the translucent bar behind each solid bar is the same language's *baseline* result (idiomatic set, [`day11`](../../day11/README.md)); the label shows the optimized value and its change vs the baseline.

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
    title "Optimized day 11: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 0.53 (−98%)", "C# (JIT) 0.61 (−96%)", "C++ 0.41 (−97%)", "Go 0.54 (−98%)", "Rust 0.42 (−94%)", "Python 30.8 (−85%)", "Haskell 1.51 (−99%)"]
    y-axis "time, ms" 0 --> 300
    bar [26.2, 16.3, -300, 22.7, 7.59, -300, 162.8]
    bar [-300, -300, 14.8, -300, -300, -300, -300]
    bar [-300, -300, -300, -300, -300, 201.7, -300]
    bar [0.53, 0.61, -300, 0.54, 0.42, -300, 1.51]
    bar [-300, -300, 0.41, -300, -300, -300, -300]
    bar [-300, -300, -300, -300, -300, 30.8, -300]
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
    title "Optimized day 11: parse, in-process median (µs)"
    x-axis ["C# (AOT) 26.8 (−42%)", "C# (JIT) 22.4 (−51%)", "C++ 6.46 (−60%)", "Go 18.5 (−60%)", "Rust 5.39 (−85%)", "Python 135.6 (+23%)", "Haskell 47.9 (−93%)"]
    y-axis "time, µs" 0 --> 900
    bar [46.3, 46.2, 16.2, 45.8, -900, -900, 719.8]
    bar [-900, -900, -900, -900, 35.1, -900, -900]
    bar [-900, -900, -900, -900, -900, 110.0, -900]
    bar [26.8, 22.4, 6.46, 18.5, -900, -900, 47.9]
    bar [-900, -900, -900, -900, 5.39, -900, -900]
    bar [-900, -900, -900, -900, -900, 135.6, -900]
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
    title "Optimized day 11: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 0.46 (−67%)", "C# (JIT) 0.32 (−87%)", "C++ 0.28 (−80%)", "Go 0.34 (−73%)", "Rust 0.28 (−81%)", "Python 17.7 (−9%)", "Haskell 1.09 (−78%)"]
    y-axis "time, µs" 0 --> 30
    bar [1.4, 2.5, -30, 1.27, 1.47, -30, 5.01]
    bar [-30, -30, 1.39, -30, -30, -30, -30]
    bar [-30, -30, -30, -30, -30, 19.4, -30]
    bar [0.46, 0.32, -30, 0.34, 0.28, -30, 1.09]
    bar [-30, -30, 0.28, -30, -30, -30, -30]
    bar [-30, -30, -30, -30, -30, 17.7, -30]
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
    title "Optimized day 11: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 0.51 (−98%)", "C# (JIT) 0.58 (−96%)", "C++ 0.4 (−97%)", "Go 0.52 (−98%)", "Rust 0.41 (−95%)", "Python 30.7 (−85%)", "Haskell 1.46 (−99%)"]
    y-axis "time, ms" 0 --> 300
    bar [26.2, 16.3, -300, 22.7, 7.55, -300, 162.1]
    bar [-300, -300, 14.8, -300, -300, -300, -300]
    bar [-300, -300, -300, -300, -300, 201.6, -300]
    bar [0.51, 0.58, -300, 0.52, 0.41, -300, 1.46]
    bar [-300, -300, 0.4, -300, -300, -300, -300]
    bar [-300, -300, -300, -300, -300, 30.7, -300]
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
    title "Optimized day 11: whole process, mean (ms)"
    x-axis ["C# (AOT) 3.23 (−90%)", "C# (JIT) 34.1 (−70%)", "C++ 3.9 (−76%)", "Go 3.28 (−87%)", "Rust 3.86 (−53%)", "Python 41.5 (−82%)", "Haskell 6.29 (−96%)"]
    y-axis "time, ms" 0 --> 300
    bar [-300, 113.3, 16.3, 25.5, 8.18, -300, 168.2]
    bar [31.1, -300, -300, -300, -300, -300, -300]
    bar [-300, -300, -300, -300, -300, 227.2, -300]
    bar [-300, 34.1, 3.9, 3.28, 3.86, -300, 6.29]
    bar [3.23, -300, -300, -300, -300, -300, -300]
    bar [-300, -300, -300, -300, -300, 41.5, -300]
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
    title "Optimized day 11: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 7.2 (−53%)", "C# (JIT) 31.3 (−22%)", "C++ 11.3 (+55%)", "Go 6.2 (−53%)", "Rust 9.9 (+69%)", "Python 33.1 (−40%)", "Haskell 15.7 (−66%)"]
    y-axis "peak RSS, MB" 0 --> 70
    bar [15.3, 40.3, 7.3, -70, 5.9, -70, 46.8]
    bar [-70, -70, -70, 13.1, -70, -70, -70]
    bar [-70, -70, -70, -70, -70, 54.7, -70]
    bar [7.2, 31.3, 11.3, -70, 9.9, -70, 15.7]
    bar [-70, -70, -70, 6.2, -70, -70, -70]
    bar [-70, -70, -70, -70, -70, 33.1, -70]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [optimized leaderboard in the root README](../../README.md#optimized-leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 534.6 | 0 | 0 | 0 | **0** | 7.2 | **0** | **0** |
| C# (JIT) | 606.4 | 0 | 0 | 0 | **0** | 31.3 | **0** | **0** |
| C++ | 406.4 | +0.25 | +0.25 | +0.5 | **+1** | 11.3 | **0** | **+1** |
| Go | 537.2 | 0 | 0 | 0 | **0** | 6.2 | **+1** | **+1** |
| Rust | 418.4 | 0 | 0 | 0 | **0** | 9.9 | **0** | **0** |
| Python | 30815.3 | −0.25 | −0.25 | −0.5 | **−1** | 33.1 | **−1** | **−2** |
| Haskell | 1510.5 | 0 | 0 | 0 | **0** | 15.7 | **0** | **0** |

<!-- BENCH:END -->
