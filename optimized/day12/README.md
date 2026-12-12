# Optimized day 12: Unfathomable Workshop

[Puzzle page](https://adventofcode.com/2026/day/12) · Baseline (idiomatic) solutions and the problem statement in
my own words: [`day12`](../../day12/README.md) · Rules and build flags of the optimized set:
[`optimized/README.md`](../README.md)

## Where the baseline spends its time

From `day12/bench/results.json` (in-process medians). **Part 1 is everything:** 36.2 ms Rust, 43.1 ms C++,
52.3 / 54.3 ms C# (JIT / AOT), 73.1 ms Go, 249 ms Haskell, 591 ms Python; parse is 55–93 µs compiled, 178 µs
Python, 1.7 ms Haskell, and part 2 is a stub (the last star is free). Part 1 runs 9 levels × 36 room types ×
4 sources = 1 296 Dijkstra runs, each over all 4n² = 1 444 (sub-block, side) nodes with a binary heap, while the
level-0 matrices come from 144 grid BFS runs. Nothing is reused between levels although the *shape* of every
room's graph never changes – only its edge weights grow (≈ ×30 per level).

## Optimizations

Shared by all languages (the same model and the same answers as the baseline: a symmetric 4×4 door-to-door
matrix per room type and level). The before → after steps are C++ part 1 medians measured while developing it.

1. **Structure once, weights per level.** Which door pairs of a sub-block are connected (a 6-bit pattern per room)
   does not depend on distances, so every room's graph is built once per pattern vector (it never changed after
   level 0 on my input; a changed pattern triggers a rebuild): dead ends are peeled off (degree ≤ 1), chains of
   degree-2 nodes become single edges whose weight is "sum of these matrix entries" (a list of term indices,
   evaluated per level by one gather + prefix sum). The pattern of the next level falls out of the same pass
   (connected components of the doors). Together with 2. and 3.: **43.1 → 3.68 ms**.
2. **Shortest-path trees are reused, with a certificate.** Dijkstra runs only when a room has no tree yet or the old
   tree fails its check: distances are recomputed along the tree with the new weights (one pass in tree order) and
   every non-tree edge is checked both ways (`d[u] + w ≥ d[v]`, `d[v] + w ≥ d[u]`). A tree that passes is exactly a
   shortest-path tree, so the answer stays exact. On my input all 51 trees are built at level 1 and every check
   passes at levels 2–9: **51 Dijkstra runs instead of 1 296**.
3. **Symmetry and need.** Distances are symmetric, so only sources Top, Bottom, Left run and only for door pairs the
   pattern says are connected (51 of the 108 possible); the top level needs only root Left → Right; rooms not used
   below the root would be skipped.
4. **Door points instead of (sub-block, side) nodes.** One node per doorway between two neighbouring sub-blocks plus
   the block's four doors (688 instead of 1 444 nodes); an edge per connected door pair of a sub-block weighs
   "matrix entry + 1" (the step through the next doorway; the one extra step per path is subtracted at the end).
   Outer doorways other than the four middle ones are dropped: by the triangle inequality of the sub-block's own
   matrix a detour through them is never shorter. After peeling and contraction a room has on average 145 junctions,
   236 edges and 306 terms (259 live door points). **2.66 → 1.88 ms.**
5. **Lean build and heap.** Flat fixed-stride neighbour slots filled in one pass instead of neighbour callbacks
   (**3.68 → 2.66 ms**, done before 4.), chain interiors marked so each chain is walked once and reserved scratch
   buffers (**1.88 → 1.72 ms**); Dijkstra with packed 64-bit
   keys `distance << bits | node` in a hand-written binary heap when the total edge weight fits (else a
   (distance, node) heap) (**1.72 → 1.59 ms**).
6. **Parse from raw bytes** into two flat arrays (room indices via a 256-entry table, floor bits), validated (equal
   square sizes, known names); a walled-up doorway sends the input to the baseline algorithm (`solveReference`, also
   used by the tests), because the baseline's BFS starts from such a door cell anyway.

Where the final C++ time goes (instrumented run): graph build for 36 rooms ≈ 0.8 ms, the 51 level-1 Dijkstra runs
≈ 0.33 ms, level-0 BFS ≈ 0.19 ms, edge weights ≈ 0.08 ms and tree checks ≈ 0.09 ms for all 8 later levels together.

### Per language

| Variant | Parse | Part 1 | Part 2 | Notes |
|---|---|---|---|---|
| C++ | `memchr` line scan, 256-entry name table → flat arrays | door-point graph, peel + contract once, tree certificates, packed-key binary heap | stub | `-O3 -march=native -flto`; fastest part 1 and total (1.61 ms, 26.8×) |
| Rust | same | same design (safe Rust, slices), scratch buffers copied out at exact size | stub | `target-cpu=native`, fat LTO; 18.1×; lowest peak RSS (2.8 MB) |
| C# (AOT / JIT) | `ReadOnlySpan<byte>` + `IndexOf`, no strings | same with plain arrays and counters; `PriorityQueue` only as the large-weight fallback | stub | 28.5× AOT, 27.7× JIT (1.89 ms in-process, ≈ AOT) |
| Go | `bytes.IndexByte`, `[256]uint8` tables (no per-byte branch) | same; `container/heap` only for the large-weight fallback | stub | `GOAMD64=v3`; 33.8× (parse 55.5 → 47.0 µs) |
| Python | split at the headers, `bytes.split()` per block, one `join` + `translate` for all names and walls | level 0 for all rooms at once: bit-parallel BFS over one big integer holding every padded diagram (a step = four shifts, ORs, ANDs); trees stored as Euler tours of term indices, checked per level with one `map` gather + `itertools.accumulate` + `all(map(...))` over the non-tree edges | stub | `python3 -S`; 14.8×; the per-room graph build (≈ 18 ms) is now the largest part |
| Haskell | strict `ByteString`, `breakSubstring` + `words`, `runSTUArray` | the C++ design in `ST` on `STUArray`s (`unsafeRead`/`unsafeWrite`), packed `Int` keys in an unboxed heap, `Data.Set` only as fallback | stub | 58.5× (part 1 249 → 4.0 ms, parse 1.68 → 0.27 ms) |

### What did not work / limits

* Compacting each live node's neighbour list after peeling, so the chain walk needs no dead check: slower overall in
  C++ (1.88 → 1.97 ms) – the extra pass over all 688 door points costs more than it saves.
* Python: building the adjacency pair-major (`bytes.translate` + `itertools.compress` over the cells of each door
  pair) instead of cell by cell made no measurable difference (39.5 vs 39.9 ms); the list appends dominate.
  Python's level loop costs ≈ 12 ms although only gathers, prefix sums and comparisons are left: every tree has an
  Euler tour of ≈ 428 terms and ≈ 84 non-tree edges to check per level.
* Considered, not implemented: a precomputed min-plus elimination program per room (no heap at all). With ≈ 145
  junctions its estimated operation count per room and level is in the range of the current tree check, while
  building it would cost about as much as the current graph build.
* Peak RSS of C++ (3.7 → 4.4 MB) and Rust (2.3 → 2.8 MB) is slightly above the baseline: the contracted graphs and
  trees of all 36 rooms stay alive across the levels. Building them in scratch buffers and copying them out at
  their exact size brought C++ down from 4.9 MB and Rust from 3.3 MB.
* The tree reuse relies on nothing about the input: a failed certificate just runs Dijkstra again, a changed
  pattern rebuilds the graph (both paths are exercised by the random tests below).

## Correctness

All seven variants print the same answers as the baseline (`scripts/run.sh -O 12` → `AGREE`, identical to the
accepted baseline answers). The puzzle examples are kept as tests (0–3 expansions: 40 / 222 / 1168 / 6006, part 1
19 472 200), plus random workshops (1–5 room types, random walls with open doorways) compared against the
baseline algorithm: 300 workshops with n = 3–9 and up to 8 expansions (4 for n ≥ 7) in C++, Rust, C# and Go, 200
with n = 3–7 and up to 7 expansions in Python, 150 with n = 3–7 and up to 6 expansions in Haskell. Dense
random mazes make the shortest-path trees change between levels: with the certificate check disabled the random
tests fail (checked in C++, Go, Rust and Python), so the Dijkstra fallback is exercised. Python additionally tests
CR LF / indented input and the walled-doorway fallback.

Speed-up summary (generated table below): C++ 26.8×, C# AOT 28.5×, C# JIT 27.7×, Go 33.8×, Rust 18.1×, Python
14.8×, Haskell 58.5×; every compiled variant now needs 1.6–2.2 ms in-process (Haskell 4.3 ms, Python 40 ms). The
charts draw each language's baseline result as a translucent ghost bar behind the solid optimized bar.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-12T08:35:17+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.115+.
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
| C# (AOT) | 33.27 | 1875.4 | 0.048 | 1908.7 | 3.74 ± 0.19 | 3.52 | 4.3 |
| C# (JIT) | 33.52 | 1855.4 | 0.097 | 1889.0 | 64.18 ± 1.74 | 61.83 | 31.6 |
| C++ | 34.65 | 1572.7 | 0.047 | 1607.4 | 2.84 ± 0.20 | 2.71 | 4.4 |
| Go | 47.00 | 2120.6 | 0.112 | 2167.7 | 3.83 ± 0.20 | 3.53 | 3.8 |
| Rust | 43.06 | 1965.2 | 0.048 | 2008.3 | 2.86 ± 0.17 | 2.74 | 2.8 |
| Python | 130.3 | 39941.7 | 0.853 | 40072.9 | 50.59 ± 1.22 | 49.58 | 13.2 |
| Haskell | 266.2 | 4012.6 | 0.257 | 4279.1 | 7.25 ± 0.40 | 7.00 | 9.9 |

### Optimized vs baseline

Speed-up = baseline time / optimized time of the same language (same machine, same protocol; the baseline numbers are those in [`day12/bench/results.json`](../../day12/bench/results.json)). Points are scored separately within each set.

| Implementation | Baseline total, µs | Optimized total, µs | Speed-up | Parse | Part 1 | Part 2 | Peak RSS, MB (baseline → optimized) | Day points (baseline → optimized) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| C# (AOT) | 54381.4 | 1908.7 | **28.5×** (−96%) | 2.8× | 28.9× | 1.1× | 9.3 → 4.3 | 0 → 0 |
| C# (JIT) | 52329.0 | 1889.0 | **27.7×** (−96%) | 2.2× | 28.2× | 2.0× | 37.2 → 31.6 | 0 → −1 |
| C++ | 43159.0 | 1607.4 | **26.8×** (−96%) | 2.3× | 27.4× | 1.2× | 3.7 → 4.4 | 0 → +0.75 |
| Go | 73173.1 | 2167.7 | **33.8×** (−97%) | 1.2× | 34.5× | 1.0× | 7.3 → 3.8 | 0 → 0 |
| Rust | 36315.8 | 2008.3 | **18.1×** (−94%) | 2.1× | 18.4× | 1.5× | 2.3 → 2.8 | +1.75 → +1 |
| Python | 591385.2 | 40072.9 | **14.8×** (−93%) | 1.4× | 14.8× | 1.7× | 12.2 → 13.2 | −0.75 → −0.75 |
| Haskell | 250498.5 | 4279.1 | **58.5×** (−98%) | 6.3× | 62.0× | 1.7× | 63.8 → 9.9 | −1 → 0 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.
**Ghosts:** the translucent bar behind each solid bar is the same language's *baseline* result (idiomatic set, [`day12`](../../day12/README.md)); the label shows the optimized value and its change vs the baseline.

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
    title "Optimized day 12: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 1.91 (−96%)", "C# (JIT) 1.89 (−96%)", "C++ 1.61 (−96%)", "Go 2.17 (−97%)", "Rust 2.01 (−94%)", "Python 40.1 (−93%)", "Haskell 4.28 (−98%)"]
    y-axis "time, ms" 0 --> 700
    bar [54.4, 52.3, -700, 73.2, 36.3, -700, 250.5]
    bar [-700, -700, 43.2, -700, -700, -700, -700]
    bar [-700, -700, -700, -700, -700, 591.4, -700]
    bar [1.91, 1.89, -700, 2.17, 2.01, -700, 4.28]
    bar [-700, -700, 1.61, -700, -700, -700, -700]
    bar [-700, -700, -700, -700, -700, 40.1, -700]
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
    title "Optimized day 12: parse, in-process median (µs)"
    x-axis ["C# (AOT) 33.3 (−64%)", "C# (JIT) 33.5 (−54%)", "C++ 34.6 (−57%)", "Go 47 (−15%)", "Rust 43.1 (−52%)", "Python 130.3 (−27%)", "Haskell 266.2 (−84%)"]
    y-axis "time, µs" 0 --> 2000
    bar [-2000, 72.9, 80.6, 55.5, 90.3, 178.4, -2000]
    bar [93.0, -2000, -2000, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, -2000, 1680.5]
    bar [-2000, 33.5, 34.6, 47.0, 43.1, 130.3, -2000]
    bar [33.3, -2000, -2000, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, -2000, 266.2]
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
    title "Optimized day 12: part 1, in-process median (ms)"
    x-axis ["C# (AOT) 1.88 (−97%)", "C# (JIT) 1.86 (−96%)", "C++ 1.57 (−96%)", "Go 2.12 (−97%)", "Rust 1.97 (−95%)", "Python 39.9 (−93%)", "Haskell 4.01 (−98%)"]
    y-axis "time, ms" 0 --> 700
    bar [54.3, 52.3, -700, 73.1, 36.2, -700, 248.8]
    bar [-700, -700, 43.1, -700, -700, -700, -700]
    bar [-700, -700, -700, -700, -700, 591.2, -700]
    bar [1.88, 1.86, -700, 2.12, 1.97, -700, 4.01]
    bar [-700, -700, 1.57, -700, -700, -700, -700]
    bar [-700, -700, -700, -700, -700, 39.9, -700]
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
    title "Optimized day 12: part 2, in-process median (µs)"
    x-axis ["C# (AOT) 0.048 (−9%)", "C# (JIT) 0.097 (−51%)", "C++ 0.047 (−16%)", "Go 0.11 (+4%)", "Rust 0.048 (−34%)", "Python 0.85 (−41%)", "Haskell 0.26 (−41%)"]
    y-axis "time, µs" 0 --> 2
    bar [0.053, 0.2, -2, 0.11, 0.073, -2, 0.43]
    bar [-2, -2, 0.056, -2, -2, -2, -2]
    bar [-2, -2, -2, -2, -2, 1.45, -2]
    bar [0.048, 0.097, -2, 0.11, 0.048, -2, 0.26]
    bar [-2, -2, 0.047, -2, -2, -2, -2]
    bar [-2, -2, -2, -2, -2, 0.85, -2]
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
    title "Optimized day 12: whole process, mean (ms)"
    x-axis ["C# (AOT) 3.74 (−94%)", "C# (JIT) 64.2 (−68%)", "C++ 2.84 (−94%)", "Go 3.83 (−95%)", "Rust 2.86 (−92%)", "Python 50.6 (−92%)", "Haskell 7.25 (−97%)"]
    y-axis "time, ms" 0 --> 800
    bar [59.9, -800, -800, 77.0, 36.8, 627.4, 285.6]
    bar [-800, -800, 44.7, -800, -800, -800, -800]
    bar [-800, 197.7, -800, -800, -800, -800, -800]
    bar [3.74, -800, -800, 3.83, 2.86, 50.6, 7.25]
    bar [-800, -800, 2.84, -800, -800, -800, -800]
    bar [-800, 64.2, -800, -800, -800, -800, -800]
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
    title "Optimized day 12: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 4.3 (−53%)", "C# (JIT) 31.6 (−15%)", "C++ 4.4 (+19%)", "Go 3.8 (−48%)", "Rust 2.8 (+25%)", "Python 13.2 (+8%)", "Haskell 9.9 (−85%)"]
    y-axis "peak RSS, MB" 0 --> 80
    bar [9.3, -80, 3.7, 7.3, -80, 12.2, 63.8]
    bar [-80, -80, -80, -80, 2.3, -80, -80]
    bar [-80, 37.2, -80, -80, -80, -80, -80]
    bar [4.3, -80, 4.4, 3.8, -80, 13.2, 9.9]
    bar [-80, -80, -80, -80, 2.8, -80, -80]
    bar [-80, 31.6, -80, -80, -80, -80, -80]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. This day has no real part 2 (stub), so the part 2 speed component awards no points. The chart colours of the speed chart follow the total. Cumulative standings: [optimized leaderboard in the root README](../../README.md#optimized-leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 1908.7 | 0 | 0 | 0 | **0** | 4.3 | **0** | **0** |
| C# (JIT) | 1889.0 | 0 | 0 | 0 | **0** | 31.6 | **−1** | **−1** |
| C++ | 1607.4 | +0.25 | 0 | +0.5 | **+0.75** | 4.4 | **0** | **+0.75** |
| Go | 2167.7 | 0 | 0 | 0 | **0** | 3.8 | **0** | **0** |
| Rust | 2008.3 | 0 | 0 | 0 | **0** | 2.8 | **+1** | **+1** |
| Python | 40072.9 | −0.25 | 0 | −0.5 | **−0.75** | 13.2 | **0** | **−0.75** |
| Haskell | 4279.1 | 0 | 0 | 0 | **0** | 9.9 | **0** | **0** |

<!-- BENCH:END -->
