# Optimized day 9: Peaceful Parlor

[Puzzle page](https://adventofcode.com/2026/day/9) · Baseline (idiomatic) solutions and the problem statement in
my own words: [`day09`](../../day09/README.md) · Rules and build flags of the optimized set:
[`optimized/README.md`](../README.md)

## Where the baseline spends its time

From `day09/bench/results.json` (in-process medians). Parse is small everywhere (82–128 µs compiled, 1.6–1.9 ms
Python/Haskell). **Part 1** – the local propagation with a FIFO queue of tiles – costs 1.2–2.2 ms in the compiled
languages (Rust 1223 µs, C++ 1324, C# ≈ 1790–1800, Go 2223), 5.3 ms in Haskell and 70.5 ms in Python. **Part 2**
dominates: 3.1–7.7 ms compiled (C++ 3077, Rust 3356, C# 4353–4464, Go 7662), 263 ms Haskell, 1.54 s Python. The
baseline search visits ≈ 1 700 branch points (2 232 sides are still unknown after the local rules), and each failed
guess also clears the n-sized "queued" array – about 35 million byte writes per run – plus the propagation and the
undo of every guess.

## Optimizations

Shared by all languages (numbers: C++ in-process medians measured during development on the benchmark machine,
µs before → after):

1. **The path-end rule removes the search.** Every partial path stores its other end and its length at both ends.
   When a new connection makes the two ends of one path neighbours and the path does not hold every tile yet, the side
   between them is blocked immediately (connecting it would close a short loop). This is a deduction, not a check
   after a guess, and with it the propagation decides **every** side of my input: the search visits **0** branch
   points instead of ≈ 1 700. The search (with an undo trail, or array snapshots in Haskell) stays as the fallback for
   boards that need guessing; it stops at the first complete loop (the puzzle guarantees there is exactly one).
   Together with the byte state below, C++ part 2: 3077 → 989.
2. **One byte per tile** – connected sides in bits 0-3, blocked sides in bits 4-7, obstructions and the border 0xFF
   (no free side, never act). The whole degree rule (contradiction / sides to connect / sides to block) is one
   256-entry table lookup, a side is written on both tiles at once (no mirroring pass), and the board is 20 KB
   instead of several int arrays. C++ part 1: 1324 → ≈ 560.
3. **Branch-free initial state.** The grid is random, so `if tile kind …` branches mispredict constantly; the initial
   masks come from per-direction lookup tables / byte selects that GCC vectorizes. C++ part 1: ≈ 560 → ≈ 300
   (initial state 275 → 45); in C# the branchy version cost 340 µs of the 390 µs part 1.
4. **Synchronous sweeps instead of a work-list** (C++, Rust, C#, Python). The local rules reach their fixpoint on my
   input after 20 sweeps if every tile is updated simultaneously from the previous state. A sweep is two straight
   passes over the 20 000 bytes: (a) action of every tile – the 256-entry table looked up 64 tiles at a time with two
   AVX-512 VBMI `vpermi2b` 128-byte permutes selected by the top bit; (b) OR each action into its tile and the mirrored
   bits into the four neighbours (`(act[i−1] & 0x22) << 2`, `(act[i+1] & 0x88) >> 2`, `(act[i−s] & 0x44) >> 2`,
   `(act[i+s] & 0x11) << 2`), a plain vectorized loop. Boards needing more than 48 sweeps finish with the work-list.
   C++ part 1: ≈ 212 (branch-free work-list, 11 000 pops at ≈ 15 ns) → ≈ 57; final benchmark 44.3 µs.
5. **Part 2 reuses the fast local fixpoint**, then builds the path data in one pass instead of 17 910 union
   operations: find the tiles with one connection (AVX-512 popcount compare → bit mask), walk each path from one end
   to the other and store partner end + length at both ends. One hop is a dependency chain (load, mask, `tzcnt`,
   offset, add), so eight walkers run side by side and a walker that arrives takes the next unvisited end. Path data
   is never initialised for other tiles: a tile that just got its first connection is treated as a path of its own.
   Undo records are written only once the search starts. C++ part 2: ≈ 670 → 516 (fast local first, no trail at
   the top level) → 445 (walk instead of joins) → 290 (sweeps) → ≈ 200 (vectorized counts, ends, cost) → 157 (eight
   walkers).
6. **Cost sum per row:** Σ cost × (1 + r + 1000 c) = (1 + r) · Σ cost + 1000 · Σ cost · c. In C++ the costs of 64
   tiles come from one `vpshufb`, Σ cost from `vpsadbw` and Σ cost · c from `vpmaddubsw` with the column numbers as
   unsigned bytes (rows up to 256 wide; wider rows use the scalar loop). Python uses row sums and column sums of a
   translated byte string (`sum(costs[c + 1 :: stride])`).

### Per language

| Variant | Parse | Part 1 | Part 2 | Notes |
|---|---|---|---|---|
| C++ | `memchr` for the line length, validated complete grid, 256-byte code table; general path for ragged / CRLF input | branch-free initial state (vectorized by GCC), AVX-512 VBMI sweeps, `vpshufb`/`vpsadbw`/`vpmaddubsw` cost | sweeps + vectorized counts / path ends, eight interleaved walkers, path-end rule propagation; `make_unique_for_overwrite` arrays | `-O3 -march=native -flto` |
| Rust | same fast / general paths (`trim_ascii`, `chunks`) | same design; `std::arch` VBMI permutes in `lookup_or`; the mirror pass and counts are auto-vectorized by LLVM | same as C++ with a scalar cost sum | the only `unsafe` is the intrinsics block |
| C# (AOT / JIT) | `IndexOf` / `Contains` on the span, pointer loop over the code table | `Vector512` compares / selects for the initial state, `Avx512Vbmi.PermuteVar64x8x2` for the actions, `Vector512` mirror pass | `ExtractMostSignificantBits` masks for counts and path ends, eight walkers on `stackalloc` spans | gated on `Avx512BW.IsSupported` – `Vector512.IsHardwareAccelerated` is false on this Xeon by default |
| Go | `bytes.IndexByte`, validated grid, table loop | table-driven branch-free initial state and **work-list** (no SIMD) | same path data / rule, eight walkers | `GOAMD64=v3`; part 1 is the slowest compiled one (254 µs) because 11 000 work-list pops cost ≈ 20 ns each |
| Python | one `bytes.translate` of the whole text, rows copied between border bytes | initial state = four `translate`s + big-integer shifts by one row / one byte; each sweep = one `translate` + about ten big-integer operations over the 20 000-byte board | sweeps as in part 1, then the path walk and the final propagation in Python (dict for path data, a set for queued tiles) | `python3 -S`; 2 ms for part 1 instead of 70 ms |
| Haskell | strict `ByteString`, `runSTUArray` with `unsafeWrite` | `STUArray` state, table-driven initial state and work-list with `unsafeRead`/`unsafeWrite` | same path walk and path-end rule in `ST`; the fallback search restores array snapshots instead of keeping a trail | part 2 1.1 ms vs 263 ms in the baseline |

### What did not work

* **Letting GCC vectorize the sweeps without intrinsics:** with the degree rule written as byte arithmetic
  (popcounts of nibbles and compares) GCC vectorized the mirror pass but not the action pass, and 21 scalar sweeps
  made C++ part 1 *slower* than the work-list (1035 µs vs ≈ 212 µs). The VBMI table lookup fixed it (≈ 57 µs).
* **Four walkers in fixed batches:** a batch waits for its longest path, so the loop ran 12 001 iterations for
  ≈ 19 000 hops and gained nothing (≈ 90 µs either way); refilling a walker as soon as it arrives does help.
* **Go and Haskell sweeps:** without byte-wide SIMD a sweep costs a full scalar pass over the board per step, 21 of
  them are more work than the ≈ 11 000 work-list pops, so these two keep the work-list.

## Correctness

All seven variants print the same answers as the baseline (`scripts/run.sh -O 9` → `AGREE`, identical to the
baseline answers); the three statement boards are tests in every language (both parts), plus a CRLF / no-final-newline
variant for the general parse path. Limitation: the three statement boards and my input are all decided by the
propagation alone (0 branch points), so the fallback search is compiled and kept in every variant but not exercised
by these tests.

Speed-up summary (generated table below): 15–28× for the compiled languages (C++ 207 µs, C# JIT 228 µs, Rust 239 µs,
C# AOT 270 µs, Go 682 µs), 149× for Python (10.9 ms) and 163× for Haskell (1.66 ms). The charts draw each language's
baseline result as a translucent ghost bar behind the solid optimized bar.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-09T10:05:24+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.18.66+.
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
| C# (AOT) | 11.76 | 49.26 | 208.8 | 269.8 | 1.86 ± 0.22 | 1.46 | 4.0 |
| C# (JIT) | 9.63 | 44.67 | 173.8 | 228.1 | 50.30 ± 3.39 | 46.02 | 30.7 |
| C++ | 5.61 | 44.32 | 156.8 | 206.7 | 1.39 ± 0.20 | 1.08 | 3.9 |
| Go | 8.76 | 253.8 | 419.7 | 682.3 | 2.10 ± 0.35 | 1.59 | 2.5 |
| Rust | 5.23 | 50.04 | 183.7 | 239.0 | 1.02 ± 0.52 | 0.73 | 2.3 |
| Python | 67.77 | 2053.5 | 8737.9 | 10859.2 | 18.97 ± 2.23 | 17.09 | 8.8 |
| Haskell | 55.32 | 463.7 | 1138.1 | 1657.2 | 4.00 ± 0.40 | 3.15 | 7.9 |

### Optimized vs baseline

Speed-up = baseline time / optimized time of the same language (same machine, same protocol; the baseline numbers are those in [`day09/bench/results.json`](../../day09/bench/results.json)). Points are scored separately within each set.

| Implementation | Baseline total, µs | Optimized total, µs | Speed-up | Parse | Part 1 | Part 2 | Peak RSS, MB (baseline → optimized) | Day points (baseline → optimized) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| C# (AOT) | 6269.3 | 269.8 | **23.2×** (−96%) | 10.9× | 36.3× | 20.8× | 7.8 → 4.0 | 0 → 0 |
| C# (JIT) | 6378.6 | 228.1 | **28.0×** (−96%) | 11.5× | 40.4× | 25.7× | 34.5 → 30.7 | −1 → −1 |
| C++ | 4520.9 | 206.7 | **21.9×** (−95%) | 21.3× | 29.9× | 19.6× | 5.2 → 3.9 | +0.75 → +1 |
| Go | 10010.0 | 682.3 | **14.7×** (−93%) | 14.3× | 8.8× | 18.3× | 10.8 → 2.5 | 0 → 0 |
| Rust | 4660.8 | 239.0 | **19.5×** (−95%) | 15.6× | 24.4× | 18.3× | 5.0 → 2.3 | +1.25 → +1 |
| Python | 1616443.9 | 10859.2 | **148.9×** (−99%) | 27.4× | 34.4× | 176.7× | 20.5 → 8.8 | −1 → −1 |
| Haskell | 270178.1 | 1657.2 | **163.0×** (−99%) | 29.7× | 11.5× | 231.3× | 26.7 → 7.9 | 0 → 0 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.
**Ghosts:** the translucent bar behind each solid bar is the same language's *baseline* result (idiomatic set, [`day09`](../../day09/README.md)); the label shows the optimized value and its change vs the baseline.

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
    title "Optimized day 9: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 0.27 (−96%)", "C# (JIT) 0.23 (−96%)", "C++ 0.21 (−95%)", "Go 0.68 (−93%)", "Rust 0.24 (−95%)", "Python 10.9 (−99%)", "Haskell 1.66 (−99%)"]
    y-axis "time, ms" 0 --> 2000
    bar [6.27, 6.38, -2000, 10.0, 4.66, -2000, 270.2]
    bar [-2000, -2000, 4.52, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 1616.4, -2000]
    bar [0.27, 0.23, -2000, 0.68, 0.24, -2000, 1.66]
    bar [-2000, -2000, 0.21, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 10.9, -2000]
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
    title "Optimized day 9: parse, in-process median (µs)"
    x-axis ["C# (AOT) 11.8 (−91%)", "C# (JIT) 9.63 (−91%)", "C++ 5.61 (−95%)", "Go 8.76 (−93%)", "Rust 5.23 (−94%)", "Python 67.8 (−96%)", "Haskell 55.3 (−97%)"]
    y-axis "time, µs" 0 --> 3000
    bar [127.8, 111.0, 119.3, 124.9, -3000, -3000, 1644.6]
    bar [-3000, -3000, -3000, -3000, 81.8, -3000, -3000]
    bar [-3000, -3000, -3000, -3000, -3000, 1858.4, -3000]
    bar [11.8, 9.63, 5.61, 8.76, -3000, -3000, 55.3]
    bar [-3000, -3000, -3000, -3000, 5.23, -3000, -3000]
    bar [-3000, -3000, -3000, -3000, -3000, 67.8, -3000]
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
    title "Optimized day 9: part 1, in-process median (ms)"
    x-axis ["C# (AOT) 0.049 (−97%)", "C# (JIT) 0.045 (−98%)", "C++ 0.044 (−97%)", "Go 0.25 (−89%)", "Rust 0.05 (−96%)", "Python 2.05 (−97%)", "Haskell 0.46 (−91%)"]
    y-axis "time, ms" 0 --> 90
    bar [1.79, 1.8, -90, 2.22, 1.22, -90, 5.31]
    bar [-90, -90, 1.32, -90, -90, -90, -90]
    bar [-90, -90, -90, -90, -90, 70.5, -90]
    bar [0.049, 0.045, -90, 0.25, 0.05, -90, 0.46]
    bar [-90, -90, 0.044, -90, -90, -90, -90]
    bar [-90, -90, -90, -90, -90, 2.05, -90]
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
    title "Optimized day 9: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 0.21 (−95%)", "C# (JIT) 0.17 (−96%)", "C++ 0.16 (−95%)", "Go 0.42 (−95%)", "Rust 0.18 (−95%)", "Python 8.74 (−99%)", "Haskell 1.14 (−99.6%)"]
    y-axis "time, ms" 0 --> 2000
    bar [4.35, 4.46, -2000, 7.66, 3.36, -2000, 263.2]
    bar [-2000, -2000, 3.08, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 1544.0, -2000]
    bar [0.21, 0.17, -2000, 0.42, 0.18, -2000, 1.14]
    bar [-2000, -2000, 0.16, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 8.74, -2000]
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
    title "Optimized day 9: whole process, mean (ms)"
    x-axis ["C# (AOT) 1.86 (−82%)", "C# (JIT) 50.3 (−20%)", "C++ 1.39 (−78%)", "Go 2.1 (−84%)", "Rust 1.02 (−83%)", "Python 19 (−99%)", "Haskell 4 (−99%)"]
    y-axis "time, ms" 0 --> 2000
    bar [10.1, -2000, 6.23, 13.0, -2000, 1593.4, 285.0]
    bar [-2000, -2000, -2000, -2000, 6.11, -2000, -2000]
    bar [-2000, 63.3, -2000, -2000, -2000, -2000, -2000]
    bar [1.86, -2000, 1.39, 2.1, -2000, 19.0, 4.0]
    bar [-2000, -2000, -2000, -2000, 1.02, -2000, -2000]
    bar [-2000, 50.3, -2000, -2000, -2000, -2000, -2000]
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
    title "Optimized day 9: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 4 (−49%)", "C# (JIT) 30.7 (−11%)", "C++ 3.9 (−25%)", "Go 2.5 (−77%)", "Rust 2.3 (−54%)", "Python 8.8 (−57%)", "Haskell 7.9 (−70%)"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [7.8, -40, 5.2, 10.8, -40, 20.5, 26.7]
    bar [-40, -40, -40, -40, 5.0, -40, -40]
    bar [-40, 34.5, -40, -40, -40, -40, -40]
    bar [4.0, -40, 3.9, 2.5, -40, 8.8, 7.9]
    bar [-40, -40, -40, -40, 2.3, -40, -40]
    bar [-40, 30.7, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [optimized leaderboard in the root README](../../README.md#optimized-leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 269.8 | 0 | 0 | 0 | **0** | 4.0 | **0** | **0** |
| C# (JIT) | 228.1 | 0 | 0 | 0 | **0** | 30.7 | **−1** | **−1** |
| C++ | 206.7 | +0.25 | +0.25 | +0.5 | **+1** | 3.9 | **0** | **+1** |
| Go | 682.3 | 0 | 0 | 0 | **0** | 2.5 | **0** | **0** |
| Rust | 239.0 | 0 | 0 | 0 | **0** | 2.3 | **+1** | **+1** |
| Python | 10859.2 | −0.25 | −0.25 | −0.5 | **−1** | 8.8 | **0** | **−1** |
| Haskell | 1657.2 | 0 | 0 | 0 | **0** | 7.9 | **0** | **0** |

<!-- BENCH:END -->
