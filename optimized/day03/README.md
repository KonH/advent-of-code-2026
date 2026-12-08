# Optimized day 3: Foggy Forest

[Puzzle page](https://adventofcode.com/2026/day/3) · Baseline (idiomatic) solutions and the problem statement in
my own words: [`day03`](../../day03/README.md) · Rules and build flags of the optimized set:
[`optimized/README.md`](../README.md)

## Where the baseline spends its time

The map is 141 × 141 with 1 560 trees. The baseline enumerates every edge vector `(dx, dy)` with `dx ≥ 1, dy ≥ 0`
and, for each vector, every row of the map, testing the four corners with row bit sets. Part 2 therefore touches
~10 000 vectors × 141 rows and dominates everything: C++ 12.2 ms, Go 12.7 ms, Rust 7.6 ms, C# AOT 8.3 ms,
C# JIT 6.5 ms, Haskell 33.7 ms, Python 115 ms. Parse (41–937 µs) and part 1 (145–2 260 µs) are small next to it.

## Optimizations

1. **Fix one corner on a tree and test all edge lengths at once.** With corner `p = (x, y)` and edge vector
   `(dx, dy)` the other corners are `q = (x+dx, y+dy)` on row `y+dy`, `c3 = (x+dx−dy, y+dx+dy)` on the diagonal
   `col − row = x − y − 2dy` (independent of `dx`!) and `c4 = (x−dy, y+dx)` on column `x−dy`. So for one tree and one
   `dy` *every* `dx` is tested together: read the row, column and diagonal bit sets starting just after the tree
   (bit `dx−1` ↔ edge length `dx`), AND them and popcount. Work drops from "vectors × rows" to "trees × dy" with
   1–3 word operations each. Part 2: C++ 12.2 ms → 0.40 ms, Rust 7.6 → 0.29 ms, C# AOT 8.3 → 0.30 ms.
2. **Unaligned 64-bit windows.** Bit sets are zero-padded so any window is one unaligned load (56 usable bits);
   two chunks are always evaluated (the second masked to zero width when the edge is short), so the hot loop has
   no data-dependent branches. Part 1 is the `dy = 0` slice of the same loop (C++ 196 → 12 µs).
3. **Parse straight into bit sets** (rows, columns and diagonals) from the raw bytes – C# AOT 75 → 15 µs,
   Haskell 937 → 61 µs.

### Per language

| Variant | Parse | Part 1 | Part 2 | Total (baseline → optimized) |
|---|---|---|---|---|
| C++ | byte scan into padded row/column/diagonal bit sets | `dy = 0` windows | tree × dy windows, AND + `popcount` | 12.5 ms → 421 µs (30×) |
| Rust | same | same | same (`u64::from_le_bytes` unaligned loads, `count_ones`) | 7.73 ms → 308 µs (25×) |
| C# (AOT / JIT) | same, `Unsafe.ReadUnaligned` windows | same | same, `BitOperations.PopCount` | AOT 8.57 ms → 322 µs (27×), JIT 6.68 ms → 311 µs (21×) |
| Go | same, windows through `unsafe` pointers (no bounds checks) | same | same, `bits.OnesCount64` | 13.0 ms → 432 µs (30×) |
| Python | the whole map is **one big integer** (one `int()` call over the translated text) | | per edge vector `popcount(G & G>>o1 & G>>o2 & G>>o3)` – a handful of C-level big-int operations instead of a loop over rows | 118 ms → 17.9 ms (6.6×) |
| Haskell | flat unboxed `Word64` array built in `ST` from a strict `ByteString` | same windows | same, `popCount`, `unsafeAt` | 35.3 ms → 823 µs (43×) |

### What did not work / limits

* Python cannot use the per-tree windows efficiently (a Python loop over 1 560 trees × dy is slower than ~10 000
  big-integer expressions), so it keeps the baseline's per-vector enumeration and only replaces the row loop with
  whole-map integer shifts; it is still the slowest variant by 40×.
* C++ is not the fastest here (421 µs vs Rust 308 µs): the inner loop is the same, and the difference comes from code
  layout; PGO (`-fprofile-use`) was not worth keeping at this scale.

## Correctness

All seven variants print the same answers as the baseline (`scripts/run.sh -O 3` → `AGREE`); the puzzle examples are
kept as tests (18 small maps from the statement with known square counts, including the full 5 × 5 and
7 × 7 forests that exercise every edge vector).

The generated table below has the speed-up of every phase; the charts draw each language's baseline result as a
translucent ghost bar behind the solid optimized bar.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-08T09:55:32+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.18.66+.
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
| C# (AOT) | 14.64 | 7.98 | 299.1 | 321.8 | 1.99 ± 0.40 | 1.45 | 3.8 |
| C# (JIT) | 13.25 | 7.74 | 290.1 | 311.1 | 28.75 ± 2.26 | 26.05 | 28.2 |
| C++ | 8.95 | 11.92 | 399.7 | 420.5 | 1.35 ± 0.18 | 0.99 | 3.8 |
| Go | 19.40 | 8.86 | 404.1 | 432.4 | 1.75 ± 0.38 | 1.21 | 1.9 |
| Rust | 13.93 | 6.95 | 287.0 | 307.9 | 1.05 ± 0.17 | 0.72 | 2.1 |
| Python | 113.8 | 506.4 | 17233.7 | 17853.9 | 26.55 ± 3.06 | 24.29 | 8.7 |
| Haskell | 61.37 | 16.70 | 745.2 | 823.2 | 2.65 ± 0.41 | 1.90 | 4.4 |

### Optimized vs baseline

Speed-up = baseline time / optimized time of the same language (same machine, same protocol; the baseline numbers are those in [`day03/bench/results.json`](../../day03/bench/results.json)). Points are scored separately within each set.

| Implementation | Baseline total, µs | Optimized total, µs | Speed-up | Parse | Part 1 | Part 2 | Peak RSS, MB (baseline → optimized) | Day points (baseline → optimized) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| C# (AOT) | 8567.3 | 321.8 | **26.6×** (−96%) | 5.1× | 19.9× | 27.9× | 3.9 → 3.8 | 0 → 0 |
| C# (JIT) | 6680.2 | 311.1 | **21.5×** (−95%) | 4.9× | 18.7× | 22.3× | 27.9 → 28.2 | 0 → −1 |
| C++ | 12459.2 | 420.5 | **29.6×** (−97%) | 4.6× | 16.4× | 30.6× | 3.7 → 3.8 | 0 → 0 |
| Go | 12979.6 | 432.4 | **30.0×** (−97%) | 3.1× | 27.4× | 31.4× | 2.1 → 1.9 | 0 → +1 |
| Rust | 7729.2 | 307.9 | **25.1×** (−96%) | 2.0× | 21.3× | 26.3× | 2.0 → 2.1 | +1 → +1 |
| Python | 118150.2 | 17853.9 | **6.6×** (−85%) | 4.5× | 4.5× | 6.7× | 12.0 → 8.7 | −1 → −1 |
| Haskell | 35293.2 | 823.2 | **42.9×** (−98%) | 15.3× | 40.8× | 45.2× | 9.0 → 4.4 | 0 → 0 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.
**Ghosts:** the translucent bar behind each solid bar is the same language's *baseline* result (idiomatic set, [`day03`](../../day03/README.md)); the label shows the optimized value and its change vs the baseline.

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
    title "Optimized day 3: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 0.32 (−96%)", "C# (JIT) 0.31 (−95%)", "C++ 0.42 (−97%)", "Go 0.43 (−97%)", "Rust 0.31 (−96%)", "Python 17.9 (−85%)", "Haskell 0.82 (−98%)"]
    y-axis "time, ms" 0 --> 200
    bar [8.57, 6.68, 12.5, 13.0, -200, -200, 35.3]
    bar [-200, -200, -200, -200, 7.73, -200, -200]
    bar [-200, -200, -200, -200, -200, 118.2, -200]
    bar [0.32, 0.31, 0.42, 0.43, -200, -200, 0.82]
    bar [-200, -200, -200, -200, 0.31, -200, -200]
    bar [-200, -200, -200, -200, -200, 17.9, -200]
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
    title "Optimized day 3: parse, in-process median (µs)"
    x-axis ["C# (AOT) 14.6 (−81%)", "C# (JIT) 13.3 (−80%)", "C++ 8.95 (−78%)", "Go 19.4 (−67%)", "Rust 13.9 (−50%)", "Python 113.8 (−78%)", "Haskell 61.4 (−93%)"]
    y-axis "time, µs" 0 --> 2000
    bar [75.4, 64.9, -2000, 59.3, 27.9, -2000, 936.8]
    bar [-2000, -2000, 41.0, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 517.7, -2000]
    bar [14.6, 13.3, -2000, 19.4, 13.9, -2000, 61.4]
    bar [-2000, -2000, 8.95, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 113.8, -2000]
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
    title "Optimized day 3: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 7.98 (−95%)", "C# (JIT) 7.74 (−95%)", "C++ 11.9 (−94%)", "Go 8.86 (−96%)", "Rust 6.95 (−95%)", "Python 506.4 (−78%)", "Haskell 16.7 (−98%)"]
    y-axis "time, µs" 0 --> 3000
    bar [159.1, 144.9, 196.0, 242.7, -3000, -3000, 680.5]
    bar [-3000, -3000, -3000, -3000, 148.3, -3000, -3000]
    bar [-3000, -3000, -3000, -3000, -3000, 2260.7, -3000]
    bar [7.98, 7.74, 11.9, 8.86, -3000, -3000, 16.7]
    bar [-3000, -3000, -3000, -3000, 6.95, -3000, -3000]
    bar [-3000, -3000, -3000, -3000, -3000, 506.4, -3000]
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
    title "Optimized day 3: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 0.3 (−96%)", "C# (JIT) 0.29 (−96%)", "C++ 0.4 (−97%)", "Go 0.4 (−97%)", "Rust 0.29 (−96%)", "Python 17.2 (−85%)", "Haskell 0.75 (−98%)"]
    y-axis "time, ms" 0 --> 200
    bar [8.33, 6.47, 12.2, 12.7, -200, -200, 33.7]
    bar [-200, -200, -200, -200, 7.55, -200, -200]
    bar [-200, -200, -200, -200, -200, 115.4, -200]
    bar [0.3, 0.29, 0.4, 0.4, -200, -200, 0.75]
    bar [-200, -200, -200, -200, 0.29, -200, -200]
    bar [-200, -200, -200, -200, -200, 17.2, -200]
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
    title "Optimized day 3: whole process, mean (ms)"
    x-axis ["C# (AOT) 1.99 (−82%)", "C# (JIT) 28.7 (−65%)", "C++ 1.35 (−90%)", "Go 1.75 (−89%)", "Rust 1.05 (−89%)", "Python 26.5 (−84%)", "Haskell 2.65 (−94%)"]
    y-axis "time, ms" 0 --> 200
    bar [11.1, -200, 13.9, 15.9, -200, 168.1, 42.2]
    bar [-200, -200, -200, -200, 9.46, -200, -200]
    bar [-200, 82.0, -200, -200, -200, -200, -200]
    bar [1.99, -200, 1.35, 1.75, -200, 26.5, 2.65]
    bar [-200, -200, -200, -200, 1.05, -200, -200]
    bar [-200, 28.7, -200, -200, -200, -200, -200]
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
    title "Optimized day 3: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.8 (−1%)", "C# (JIT) 28.2 (+1%)", "C++ 3.8 (+2%)", "Go 1.9 (−6%)", "Rust 2.1 (+1%)", "Python 8.7 (−28%)", "Haskell 4.4 (−51%)"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [3.9, -40, 3.7, -40, 2.0, 12.0, 9.0]
    bar [-40, -40, -40, 2.1, -40, -40, -40]
    bar [-40, 27.9, -40, -40, -40, -40, -40]
    bar [3.8, -40, 3.8, -40, 2.1, 8.7, 4.4]
    bar [-40, -40, -40, 1.9, -40, -40, -40]
    bar [-40, 28.2, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [optimized leaderboard in the root README](../../README.md#optimized-leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 321.8 | 0 | 0 | 0 | **0** | 3.8 | **0** | **0** |
| C# (JIT) | 311.1 | 0 | 0 | 0 | **0** | 28.2 | **−1** | **−1** |
| C++ | 420.5 | 0 | 0 | 0 | **0** | 3.8 | **0** | **0** |
| Go | 432.4 | 0 | 0 | 0 | **0** | 1.9 | **+1** | **+1** |
| Rust | 307.9 | +0.25 | +0.25 | +0.5 | **+1** | 2.1 | **0** | **+1** |
| Python | 17853.9 | −0.25 | −0.25 | −0.5 | **−1** | 8.7 | **0** | **−1** |
| Haskell | 823.2 | 0 | 0 | 0 | **0** | 4.4 | **0** | **0** |

<!-- BENCH:END -->
