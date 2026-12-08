# Optimized day 7: Lava Flows

[Puzzle page](https://adventofcode.com/2026/day/7) · Baseline (idiomatic) solutions and the problem statement in
my own words: [`day07`](../../day07/README.md) · Rules and build flags of the optimized set:
[`optimized/README.md`](../README.md)

## Where the baseline spends its time

812 rules (`at`, offset, `between`) over 915 names. Part 1 is a forward worklist (cheap: 38–58 µs compiled); part 2
is the expensive one: the baseline sets up all 812 rules as linear equations and runs **Gauss–Jordan with exact
fractions in hash maps** to find X – C++ 4.4 ms, C# JIT 4.9, Rust 5.2, C# AOT 5.7, Go 6.1, Haskell 9.0, Python
31.4 ms. Parse (224–264 µs compiled, strings as hash-map keys) is the second cost.

## Optimizations

1. **Weighted union-find for offsets.** `at` and offset rules only fix *differences*, so a union-find with potentials
   (`value(n) = V(root) + pot(n)`) merges them; the origin is an extra node with value 0. On the input 460 rules
   collapse into 456 components.
2. **A small sparse system.** Every `between` rule becomes one equation over component values
   (`2·V_t − V_a − V_b = rhs`): 352 rows with ≤ 3 terms over 455 unknowns, instead of 812 dense-ish rows.
3. **Sparse elimination modulo 2⁶¹ − 1.** Markowitz-style pivoting (always a variable with the fewest rows, from a
   bucket queue), fraction-free row updates modulo the Mersenne prime (no big rationals, no gcds), pivot rows dropped
   once used. X's variable is never chosen as a pivot, so X is determined exactly when a row `{X: c}` is left; its
   value is `rhs / c` read as a symmetric residue (the real coordinate is far below p/2). On the input: 351 pivots,
   ~1 700 term updates, rows never exceed 10 terms. Part 2: C++ 4.38 ms → 65 µs, Rust 5.22 ms → 41 µs.
4. **Parse with names as integers.** A name of ≤ 8 capital letters (SWAR letter test on 8 bytes) *is* its 64-bit
   key; longer names (≤ 13 letters) are packed base-27 with the top bit set; open-addressing hash table, rules in
   flat arrays. Parse: Rust 264 → 21 µs, C# AOT 232 → 41 µs.

### Per language

| Variant | Parse | Part 1 | Part 2 | Total (baseline → optimized) |
|---|---|---|---|---|
| C++ | padded buffer, SWAR names/numbers, open addressing | worklist on flat arrays + CSR waiting list | union-find + sparse mod-p elimination | 4.64 ms → 114 µs (41×) |
| Rust | same | same | same | 5.52 ms → 69.4 µs (80×) |
| C# (AOT / JIT) | same | same | same (`Math.BigMul` for 128-bit products) | AOT 5.98 ms → 144 µs (42×), JIT 5.23 ms → 131 µs (40×) |
| Go | same | same | same (`bits.Mul64`) | 6.36 ms → 126 µs (50×) |
| Python | one `split()` per line, word count = rule kind, names stay `bytes` dict keys | baseline worklist on dicts | union-find + sparse elimination on dicts of ints (coordinates packed into one int) instead of `Fraction` Gauss–Jordan | 33.1 → 2.97 ms (11×) |
| Haskell | `BS.words`, base-27 `Int` keys in an `IntMap` | unboxed `ST` arrays + CSR | same algorithm, 128-bit products via `timesWord2#`, a `Set` as lazy priority queue | 12.7 ms → 1.27 ms (10×) |

### What did not work / limits

* C++ ends up behind Rust (114 vs 69 µs) in all three phases with the same design; parse is the main gap
  (40 vs 21 µs). `scripts/build.sh` supports PGO for
  C++ (a `cpp/pgo` marker file), but it is not enabled for any day.
* Haskell's `IntMap` name table and persistent `Set` keep it 10–18× behind the compiled languages.

## Correctness

All seven variants print the same answers as the baseline (`scripts/run.sh -O 7` → `AGREE`); the puzzle examples are
kept as tests, plus long (> 8 letter) names and random manuals with known coordinates (Rust, Go, C#, C++, Python).

The generated table below has the speed-up of every phase; the charts draw each language's baseline result as a
translucent ghost bar behind the solid optimized bar.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-08T09:58:41+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.18.66+.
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
| C# (AOT) | 41.07 | 17.80 | 85.13 | 144.0 | 1.85 ± 0.34 | 1.31 | 3.8 |
| C# (JIT) | 32.33 | 14.79 | 84.33 | 131.5 | 33.45 ± 3.47 | 29.65 | 29.8 |
| C++ | 39.55 | 9.78 | 65.15 | 114.5 | 1.24 ± 0.30 | 0.92 | 3.9 |
| Go | 43.91 | 12.19 | 70.39 | 126.5 | 1.48 ± 0.31 | 1.06 | 2.5 |
| Rust | 21.44 | 6.84 | 41.15 | 69.43 | 0.82 ± 0.13 | 0.56 | 2.2 |
| Python | 242.1 | 235.0 | 2495.2 | 2972.3 | 10.95 ± 1.36 | 9.70 | 9.3 |
| Haskell | 456.2 | 40.20 | 770.9 | 1267.4 | 4.44 ± 0.53 | 3.50 | 8.3 |

### Optimized vs baseline

Speed-up = baseline time / optimized time of the same language (same machine, same protocol; the baseline numbers are those in [`day07/bench/results.json`](../../day07/bench/results.json)). Points are scored separately within each set.

| Implementation | Baseline total, µs | Optimized total, µs | Speed-up | Parse | Part 1 | Part 2 | Peak RSS, MB (baseline → optimized) | Day points (baseline → optimized) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| C# (AOT) | 5980.8 | 144.0 | **41.5×** (−98%) | 5.6× | 3.1× | 66.9× | 4.9 → 3.8 | 0 → 0 |
| C# (JIT) | 5228.0 | 131.5 | **39.8×** (−97%) | 7.4× | 3.9× | 58.5× | 37.6 → 29.8 | −1 → −1 |
| C++ | 4642.0 | 114.5 | **40.6×** (−98%) | 5.7× | 3.9× | 67.2× | 4.0 → 3.9 | +0.75 → 0 |
| Go | 6359.8 | 126.5 | **50.3×** (−98%) | 5.4× | 3.1× | 86.5× | 3.0 → 2.5 | +0.25 → 0 |
| Rust | 5520.5 | 69.43 | **79.5×** (−99%) | 12.3× | 5.7× | 126.8× | 2.5 → 2.2 | +1 → +2 |
| Python | 33054.7 | 2972.3 | **11.1×** (−91%) | 5.2× | 1.8× | 12.6× | 13.4 → 9.3 | −1 → −1 |
| Haskell | 12705.5 | 1267.4 | **10.0×** (−90%) | 7.5× | 6.9× | 11.7× | 10.4 → 8.3 | 0 → 0 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.
**Ghosts:** the translucent bar behind each solid bar is the same language's *baseline* result (idiomatic set, [`day07`](../../day07/README.md)); the label shows the optimized value and its change vs the baseline.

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
    title "Optimized day 7: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 0.14 (−98%)", "C# (JIT) 0.13 (−97%)", "C++ 0.11 (−98%)", "Go 0.13 (−98%)", "Rust 0.069 (−99%)", "Python 2.97 (−91%)", "Haskell 1.27 (−90%)"]
    y-axis "time, ms" 0 --> 40
    bar [5.98, 5.23, 4.64, 6.36, -40, -40, 12.7]
    bar [-40, -40, -40, -40, 5.52, -40, -40]
    bar [-40, -40, -40, -40, -40, 33.1, -40]
    bar [0.14, 0.13, 0.11, 0.13, -40, -40, 1.27]
    bar [-40, -40, -40, -40, 0.069, -40, -40]
    bar [-40, -40, -40, -40, -40, 2.97, -40]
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
    title "Optimized day 7: parse, in-process median (µs)"
    x-axis ["C# (AOT) 41.1 (−82%)", "C# (JIT) 32.3 (−86%)", "C++ 39.5 (−82%)", "Go 43.9 (−81%)", "Rust 21.4 (−92%)", "Python 242.1 (−81%)", "Haskell 456.2 (−87%)"]
    y-axis "time, µs" 0 --> 4000
    bar [231.7, 238.7, 224.4, 236.7, -4000, 1269.3, -4000]
    bar [-4000, -4000, -4000, -4000, 264.1, -4000, -4000]
    bar [-4000, -4000, -4000, -4000, -4000, -4000, 3422.7]
    bar [41.1, 32.3, 39.5, 43.9, -4000, 242.1, -4000]
    bar [-4000, -4000, -4000, -4000, 21.4, -4000, -4000]
    bar [-4000, -4000, -4000, -4000, -4000, -4000, 456.2]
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
    title "Optimized day 7: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 17.8 (−68%)", "C# (JIT) 14.8 (−74%)", "C++ 9.78 (−74%)", "Go 12.2 (−68%)", "Rust 6.84 (−83%)", "Python 235 (−44%)", "Haskell 40.2 (−86%)"]
    y-axis "time, µs" 0 --> 500
    bar [55.2, 57.9, 38.1, 37.5, -500, -500, 277.7]
    bar [-500, -500, -500, -500, 39.1, -500, -500]
    bar [-500, -500, -500, -500, -500, 418.1, -500]
    bar [17.8, 14.8, 9.78, 12.2, -500, -500, 40.2]
    bar [-500, -500, -500, -500, 6.84, -500, -500]
    bar [-500, -500, -500, -500, -500, 235.0, -500]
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
    title "Optimized day 7: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 0.085 (−99%)", "C# (JIT) 0.084 (−98%)", "C++ 0.065 (−99%)", "Go 0.07 (−99%)", "Rust 0.041 (−99%)", "Python 2.5 (−92%)", "Haskell 0.77 (−91%)"]
    y-axis "time, ms" 0 --> 40
    bar [5.69, 4.93, 4.38, 6.09, -40, -40, 9.01]
    bar [-40, -40, -40, -40, 5.22, -40, -40]
    bar [-40, -40, -40, -40, -40, 31.4, -40]
    bar [0.085, 0.084, 0.065, 0.07, -40, -40, 0.77]
    bar [-40, -40, -40, -40, 0.041, -40, -40]
    bar [-40, -40, -40, -40, -40, 2.5, -40]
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
    title "Optimized day 7: whole process, mean (ms)"
    x-axis ["C# (AOT) 1.85 (−81%)", "C# (JIT) 33.4 (−61%)", "C++ 1.24 (−80%)", "Go 1.48 (−84%)", "Rust 0.82 (−89%)", "Python 11 (−84%)", "Haskell 4.44 (−77%)"]
    y-axis "time, ms" 0 --> 100
    bar [9.57, -100, 6.11, 9.12, -100, 67.0, 19.0]
    bar [-100, -100, -100, -100, 7.43, -100, -100]
    bar [-100, 86.2, -100, -100, -100, -100, -100]
    bar [1.85, -100, 1.24, 1.48, -100, 11.0, 4.44]
    bar [-100, -100, -100, -100, 0.82, -100, -100]
    bar [-100, 33.4, -100, -100, -100, -100, -100]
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
    title "Optimized day 7: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.8 (−24%)", "C# (JIT) 29.8 (−21%)", "C++ 3.9 (−2%)", "Go 2.5 (−17%)", "Rust 2.2 (−11%)", "Python 9.3 (−31%)", "Haskell 8.3 (−20%)"]
    y-axis "peak RSS, MB" 0 --> 50
    bar [4.9, -50, 4.0, 3.0, -50, 13.4, 10.4]
    bar [-50, -50, -50, -50, 2.5, -50, -50]
    bar [-50, 37.6, -50, -50, -50, -50, -50]
    bar [3.8, -50, 3.9, 2.5, -50, 9.3, 8.3]
    bar [-50, -50, -50, -50, 2.2, -50, -50]
    bar [-50, 29.8, -50, -50, -50, -50, -50]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [optimized leaderboard in the root README](../../README.md#optimized-leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 144.0 | 0 | 0 | 0 | **0** | 3.8 | **0** | **0** |
| C# (JIT) | 131.5 | 0 | 0 | 0 | **0** | 29.8 | **−1** | **−1** |
| C++ | 114.5 | 0 | 0 | 0 | **0** | 3.9 | **0** | **0** |
| Go | 126.5 | 0 | 0 | 0 | **0** | 2.5 | **0** | **0** |
| Rust | 69.43 | +0.25 | +0.25 | +0.5 | **+1** | 2.2 | **+1** | **+2** |
| Python | 2972.3 | −0.25 | −0.25 | −0.5 | **−1** | 9.3 | **0** | **−1** |
| Haskell | 1267.4 | 0 | 0 | 0 | **0** | 8.3 | **0** | **0** |

<!-- BENCH:END -->
