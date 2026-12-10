# Optimized day 10: Icy Expanse

[Puzzle page](https://adventofcode.com/2026/day/10) · Baseline (idiomatic) solutions and the problem statement in
my own words: [`day10`](../../day10/README.md) · Rules and build flags of the optimized set:
[`optimized/README.md`](../README.md)

## Where the baseline spends its time

From `day10/bench/results.json` (in-process medians). **Part 2 is everything:** 45.8 ms Rust, 51.0 ms C++,
68.0–68.5 ms C#, 77.8 ms Go, 320 ms Haskell, 913 ms Python – more than 98 % of every language's total. The baseline
builds an exact reverse-BFS distance table for **every** robot pair over the full product space `tiles_a × tiles_b`
(hash maps / dense tables of tens of thousands of entries per pair), then runs A\* with a binary heap and a hash map of
joint states keyed by tuples or lists. Part 1 (one BFS per robot + subset DP) is 88–288 µs compiled, 1.6–2.8 ms in
Haskell / Python; parse is 13–34 µs in C++/Rust/Go but ≈ 0.9 ms in C# (string splitting) and 0.5–0.6 ms in
Haskell / Python.

## Optimizations

Shared by all languages (numbers are the final in-process medians, baseline → optimized):

1. **Part 1 without the subset DP.** On the puzzle input every robot sits alone in its own walled-off maze, so the
   robot → shelter assignment falls apart into one independent choice per maze: one layered BFS from the robot to the
   nearest shelter of its component, which also marks the whole component. A robot whose tile is already marked shares
   a maze with an earlier robot, and the region then uses the general BFS + subset DP of the baseline (covered by a
   dedicated test). Part 1: C++ 96 → 19 µs, Rust 88 → 15 µs, Haskell 1579 → 45 µs.
2. **Compact mazes.** Each robot's component is renumbered in BFS order from its shelters (parents first), with a
   flat `move[tile * 4 + dir]` table, the distance to the nearest shelter, and – if the maze fits a 64-tile bounding
   box – one bit per tile plus per-direction "can move" masks. The joint state of all robots is packed into one
   64-bit key.
3. **Cheaper but stronger pair bounds.** Instead of a full product-space table for every pair:
   * a pair where one maze fits the 64-tile box gets **exact** pair distances from a layered reverse BFS in which the
     positions of the small maze are one 64-bit set per tile of the other maze – a predecessor step for 64 tiles at
     once is a shift and two masks;
   * a pair of large **tree** mazes with one shelter each gets the **shortest common supersequence** (SCS) of the two
     robots' remaining direction strings as the bound: in a tree a robot must cross every edge of its unique path, so
     every broadcast sequence contains both path strings as subsequences. The LCS behind it is bit-parallel
     (Allison–Dix / Hyyrö) and in C++ filled lazily, one row per tile of the first maze that A\* touches. For my
     two-robot region this gives 460 against the true 475, where the single-robot bound gives only 340;
   * only the 16 pairs with the largest bound at the start are kept (with 12 robots there are 66 pairs).
4. **A\* with a bucket queue** over `f = g + h` (LIFO inside a bucket, pathmax so a child's `f` never drops below its
   parent's) and an **open-addressing hash table** `u64 key → g` (C++, Rust, C#, Go) instead of a binary heap and a
   generic map. Part 2: C++ 50 983 → 1 253 µs, Rust 45 781 → 1 370 µs.
5. **Parse from raw bytes** into one flat grid per region with a wall border (no per-line strings): C# 957 → 10 µs.

### Per language

| Variant | Parse | Part 1 | Part 2 | Notes |
|---|---|---|---|---|
| C++ | flat bordered grid from the byte buffer | layered BFS per robot, validated, DP fallback | 64-bit-set exact pair BFS, lazy bit-parallel SCS rows, bucket queue, 16-byte open-addressing slots | `-O3 -march=native -flto`; fastest part 2 and total (1.28 ms) |
| Rust | same | same | same design, `u16` tile ids | `target-cpu=native`; fastest part 1 (14.8 µs) |
| C# (AOT / JIT) | bytes → flat grid (no `string.Split`) | same | same; `BitOperations.PopCount / TrailingZeroCount / LeadingZeroCount` for the bit sets, `stackalloc` scratch | parse 957 → 10 µs; JIT 2.31 ms ≈ AOT 2.24 ms in-process |
| Go | same | same | same; `math/bits` for the bit sets and LCS (`bits.Add64` carries) | `GOAMD64=v3`, no SIMD |
| Python | `bytes.translate` of the whole region + `int(..., 2)` masks of open tiles / shelters | big-integer flood fill: one BFS layer = four shifts and one mask over the whole region | the exact pair BFS on Python ints as 64-bit sets, the LCS with one big integer per row | `python3 -S`; 17× |
| Haskell | strict `ByteString`, `runSTUArray` + `unsafeWrite` | layered BFS in `ST` on `STUArray`s with `unsafeRead`/`unsafeWrite` | same bounds; A\* with an `IntMap` of bucket lists and an `IntMap` of best costs | 11.5×; parse (194 µs) is now its largest gap |

### What did not work / limits

* Keeping all 66 pairs of the 12-robot region in the heuristic: the strongest 16 (by their bound at the start) prune
  almost as well – 853 vs 811 A\* expansions, measured during development – at about a quarter of the cost per state.
* The SCS bound is only valid for tree mazes with one shelter, and the exact 64-bit-set BFS needs one maze inside a
  64-tile bounding box; a pair that fits neither is simply left out of the maximum (the single-robot shelter distance
  still bounds it), so the bound stays admissible on other inputs but can be weaker.
* If the packed joint state needs more than 64 bits, a generic A\* (list states, single-robot bound) is used –
  correct but not fast. Part 2 assumes one maze per robot (as in the puzzle input) and reports an error otherwise.

## Correctness

All seven variants print the same answers as the baseline (`scripts/run.sh -O 10` → `AGREE`, identical to the
accepted baseline answers); the puzzle examples are kept as tests (region costs 28/36/48, part 1 48384, broadcast
costs 21/16/34, part 2), plus a region where two robots share a maze, so part 1 has to take the general subset-DP
path. A bug found while verifying: the Haskell BFS that numbers the maze tiles reversed an already ordered list, so
tile ids no longer matched their distances (out-of-bounds write → crash); fixed before benchmarking.

Speed-up summary (generated table below): 30–40× for the compiled languages (C++ 40.0×, Rust 32.9×, Go 32.6×, C# AOT
30.8×, C# JIT 30.0×), Python 17.3×, Haskell 11.5×. The charts draw each language's baseline result as a translucent
ghost bar behind the solid optimized bar.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-10T20:50:48+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.18.66+.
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
| C# (AOT) | 10.43 | 20.43 | 2212.5 | 2243.3 | 4.89 ± 0.54 | 4.08 | 6.6 |
| C# (JIT) | 11.47 | 19.68 | 2283.8 | 2314.9 | 54.99 ± 4.43 | 51.07 | 35.1 |
| C++ | 6.38 | 19.14 | 1252.8 | 1278.3 | 3.01 ± 0.21 | 2.71 | 4.8 |
| Go | 16.37 | 35.55 | 2342.1 | 2394.0 | 5.15 ± 0.66 | 3.94 | 5.8 |
| Rust | 8.57 | 14.80 | 1370.4 | 1393.8 | 2.85 ± 0.32 | 2.46 | 3.5 |
| Python | 84.45 | 852.8 | 51897.4 | 52834.6 | 62.84 ± 1.33 | 61.50 | 11.4 |
| Haskell | 194.2 | 44.95 | 27748.4 | 27987.6 | 32.38 ± 1.86 | 30.77 | 12.8 |

### Optimized vs baseline

Speed-up = baseline time / optimized time of the same language (same machine, same protocol; the baseline numbers are those in [`day10/bench/results.json`](../../day10/bench/results.json)). Points are scored separately within each set.

| Implementation | Baseline total, µs | Optimized total, µs | Speed-up | Parse | Part 1 | Part 2 | Peak RSS, MB (baseline → optimized) | Day points (baseline → optimized) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| C# (AOT) | 69071.8 | 2243.3 | **30.8×** (−97%) | 91.7× | 6.2× | 30.7× | 16.9 → 6.6 | 0 → 0 |
| C# (JIT) | 69483.7 | 2314.9 | **30.0×** (−97%) | 76.4× | 6.4× | 30.0× | 47.2 → 35.1 | −0.5 → −1 |
| C++ | 51091.1 | 1278.3 | **40.0×** (−97%) | 2.0× | 5.0× | 40.7× | 9.0 → 4.8 | 0 → +0.75 |
| Go | 78135.6 | 2394.0 | **32.6×** (−97%) | 2.1× | 8.1× | 33.2× | 46.3 → 5.8 | 0 → 0 |
| Rust | 45885.1 | 1393.8 | **32.9×** (−97%) | 1.8× | 6.0× | 33.4× | 7.9 → 3.5 | +2 → +1.25 |
| Python | 916201.9 | 52834.6 | **17.3×** (−94%) | 7.6× | 3.3× | 17.6× | 47.2 → 11.4 | −1.5 → −1 |
| Haskell | 322484.3 | 27987.6 | **11.5×** (−91%) | 2.4× | 35.1× | 11.5× | 22.7 → 12.8 | 0 → 0 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.
**Ghosts:** the translucent bar behind each solid bar is the same language's *baseline* result (idiomatic set, [`day10`](../../day10/README.md)); the label shows the optimized value and its change vs the baseline.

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
    title "Optimized day 10: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 2.24 (−97%)", "C# (JIT) 2.31 (−97%)", "C++ 1.28 (−97%)", "Go 2.39 (−97%)", "Rust 1.39 (−97%)", "Python 52.8 (−94%)", "Haskell 28 (−91%)"]
    y-axis "time, ms" 0 --> 2000
    bar [69.1, 69.5, -2000, 78.1, 45.9, -2000, 322.5]
    bar [-2000, -2000, 51.1, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 916.2, -2000]
    bar [2.24, 2.31, -2000, 2.39, 1.39, -2000, 28.0]
    bar [-2000, -2000, 1.28, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 52.8, -2000]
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
    title "Optimized day 10: parse, in-process median (µs)"
    x-axis ["C# (AOT) 10.4 (−99%)", "C# (JIT) 11.5 (−99%)", "C++ 6.38 (−51%)", "Go 16.4 (−53%)", "Rust 8.57 (−45%)", "Python 84.4 (−87%)", "Haskell 194.2 (−58%)"]
    y-axis "time, µs" 0 --> 2000
    bar [956.8, 876.2, -2000, 34.5, 15.6, 641.2, -2000]
    bar [-2000, -2000, 12.9, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, -2000, 466.7]
    bar [10.4, 11.5, -2000, 16.4, 8.57, 84.4, -2000]
    bar [-2000, -2000, 6.38, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, -2000, 194.2]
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
    title "Optimized day 10: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 20.4 (−84%)", "C# (JIT) 19.7 (−84%)", "C++ 19.1 (−80%)", "Go 35.5 (−88%)", "Rust 14.8 (−83%)", "Python 852.8 (−69%)", "Haskell 44.9 (−97%)"]
    y-axis "time, µs" 0 --> 4000
    bar [126.0, 126.4, 95.7, 288.0, -4000, -4000, 1579.0]
    bar [-4000, -4000, -4000, -4000, 88.2, -4000, -4000]
    bar [-4000, -4000, -4000, -4000, -4000, 2771.9, -4000]
    bar [20.4, 19.7, 19.1, 35.5, -4000, -4000, 44.9]
    bar [-4000, -4000, -4000, -4000, 14.8, -4000, -4000]
    bar [-4000, -4000, -4000, -4000, -4000, 852.8, -4000]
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
    title "Optimized day 10: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 2.21 (−97%)", "C# (JIT) 2.28 (−97%)", "C++ 1.25 (−98%)", "Go 2.34 (−97%)", "Rust 1.37 (−97%)", "Python 51.9 (−94%)", "Haskell 27.7 (−91%)"]
    y-axis "time, ms" 0 --> 2000
    bar [68.0, 68.5, -2000, 77.8, 45.8, -2000, 320.4]
    bar [-2000, -2000, 51.0, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 912.8, -2000]
    bar [2.21, 2.28, -2000, 2.34, 1.37, -2000, 27.7]
    bar [-2000, -2000, 1.25, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 51.9, -2000]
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
    title "Optimized day 10: whole process, mean (ms)"
    x-axis ["C# (AOT) 4.89 (−94%)", "C# (JIT) 55 (−66%)", "C++ 3.01 (−95%)", "Go 5.15 (−94%)", "Rust 2.85 (−95%)", "Python 62.8 (−93%)", "Haskell 32.4 (−90%)"]
    y-axis "time, ms" 0 --> 2000
    bar [80.8, 162.4, 56.5, 85.6, -2000, -2000, 331.5]
    bar [-2000, -2000, -2000, -2000, 54.0, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 953.5, -2000]
    bar [4.89, 55.0, 3.01, 5.15, -2000, -2000, 32.4]
    bar [-2000, -2000, -2000, -2000, 2.85, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 62.8, -2000]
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
    title "Optimized day 10: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 6.6 (−61%)", "C# (JIT) 35.1 (−26%)", "C++ 4.8 (−47%)", "Go 5.8 (−87%)", "Rust 3.5 (−56%)", "Python 11.4 (−76%)", "Haskell 12.8 (−44%)"]
    y-axis "peak RSS, MB" 0 --> 60
    bar [16.9, -60, 9.0, 46.3, -60, 47.2, 22.7]
    bar [-60, -60, -60, -60, 7.9, -60, -60]
    bar [-60, 47.2, -60, -60, -60, -60, -60]
    bar [6.6, -60, 4.8, 5.8, -60, 11.4, 12.8]
    bar [-60, -60, -60, -60, 3.5, -60, -60]
    bar [-60, 35.1, -60, -60, -60, -60, -60]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [optimized leaderboard in the root README](../../README.md#optimized-leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 2243.3 | 0 | 0 | 0 | **0** | 6.6 | **0** | **0** |
| C# (JIT) | 2314.9 | 0 | 0 | 0 | **0** | 35.1 | **−1** | **−1** |
| C++ | 1278.3 | 0 | +0.25 | +0.5 | **+0.75** | 4.8 | **0** | **+0.75** |
| Go | 2394.0 | 0 | 0 | 0 | **0** | 5.8 | **0** | **0** |
| Rust | 1393.8 | +0.25 | 0 | 0 | **+0.25** | 3.5 | **+1** | **+1.25** |
| Python | 52834.6 | −0.25 | −0.25 | −0.5 | **−1** | 11.4 | **0** | **−1** |
| Haskell | 27987.6 | 0 | 0 | 0 | **0** | 12.8 | **0** | **0** |

<!-- BENCH:END -->
