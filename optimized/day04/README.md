# Optimized day 4: Perilous Pier

[Puzzle page](https://adventofcode.com/2026/day/4) · Baseline (idiomatic) solutions and the problem statement in
my own words: [`day04`](../../day04/README.md) · Rules and build flags of the optimized set:
[`optimized/README.md`](../README.md)

## Where the baseline spends its time

A program of length `p` fits a barcode iff no two readable positions whose distance is a multiple of `p` have
different colours. The baseline tries `p = 1, 2, …` and runs `Fits(code, p)` – a symbol-by-symbol walk over the
classes – for each candidate. Part 1 has 4 010 barcodes of ≤ 8 symbols, part 2 one barcode of 20 000 symbols. All
three phases cost about the same in the compiled languages: parse 77–117 µs (a list of strings / arrays per line),
part 1 144–188 µs (per-symbol loops for every barcode and period), part 2 154–228 µs. Totals: Go 406 µs, Rust 425,
C# JIT 429, C# AOT 464, C++ 493, Haskell 2.69 ms, Python 4.41 ms.

## Optimizations

1. **One buffer, codes instead of characters.** Parse writes every barcode as codes (`?` = 0, `r o y g b v` = 1..6)
   into one flat buffer without line breaks (which is exactly part 2's barcode) plus a start offset per line. In
   C++/Rust/C# the mapping is done 64 bytes at a time with an AVX-512 shuffle on `(c >> 1) & 15`. Parse:
   C++ 102 → 4.4 µs, Rust 117 → 4.1 µs, C# AOT 94 → 14 µs.
2. **Part 1 as SWAR on one 64-bit word per barcode.** A barcode of ≤ 8 symbols is one `u64`. Comparing it with
   itself shifted by `d` bytes ("both readable and different" per byte: `nz(v) = (v + 0x7F…) & 0x80…`) yields a bit
   mask of the conflicting distances `d = 1..7`; a constant table then gives the smallest `p` none of whose
   multiples conflicts. No per-symbol loop, no branch per symbol. Part 1: C++ 163 → 8.9 µs, Rust 144 → 7.1 µs.
3. **Part 2: cheap rejection, exact check only for survivors.** A wrong period almost always shows a *direct*
   conflict between `i` and `i + p` within the first few positions, so the barcode is compared with itself shifted
   by `p`, 64 positions per AVX-512 instruction, stopping at the first conflict. A survivor gets the exact test
   `f[i] = c[i] ≠ 0 ? c[i] : f[i − p]` (the last readable colour of the class), also 64 positions at a time – exact
   because a class can hide a conflict behind `?` (`r ? b` at distance `p`). Part 2: C++ 228 → 4.5 µs,
   Rust 163 → 3.9 µs.

### Per language

| Variant | Parse | Part 1 | Part 2 | Total (baseline → optimized) |
|---|---|---|---|---|
| C++ | AVX-512 shuffle to codes | SWAR conflict mask + table | AVX-512 shifted compare, vectorised exact check | 493 → 17.7 µs (28×) |
| Rust | same (`std::arch`, scalar fallback) | same | same | 425 → 15.1 µs (28×) |
| C# (AOT / JIT) | `Vector512` shuffle | same SWAR | `Vector512` compare | AOT 464 → 36.4 µs (13×), JIT 429 → 36.9 µs (12×) |
| Go | byte table | unrolled branch-free SWAR, constant 9 × 128 table | AVX-512 via `GOEXPERIMENT=simd` (`simd/archsimd`) | 406 → 62.2 µs (6.5×) |
| Python | `bytes.translate` | all distinct barcodes (`Counter`) packed into **one big integer** of 8-byte slots; the SWAR compare runs on the whole integer at once, `bytes.translate` maps the 7-bit conflict codes to periods | big-integer set of bad distances, exact SWAR check for the few survivors | 4.41 → 1.11 ms (4.0×) |
| Haskell | strict `ByteString` → unboxed array | `Word64` SWAR + constant table | first direct conflict rejects, exact check in an unboxed `ST` array | 2.69 ms → 472 µs (5.7×) |

### What did not work / limits

* C# stays 2× behind C++/Rust, mostly in parse (14 µs vs 4 µs: a padded copy of the input plus the managed code and
  line-offset arrays are allocated on every call) and part 1 (17 µs vs 7–9 µs); part 2 is on par (4.6–5.1 µs).
* Go's experimental SIMD package helps part 2 (180 → 8.9 µs), but part 1 is still a scalar loop over 4 010 words
  (37 µs) because Go cannot vectorise it.
* Haskell has no portable SIMD in the boot packages, so part 2 uses scalar rejection; it is still 4× faster than
  the baseline thanks to early exits.

## Correctness

All seven variants print the same answers as the baseline (`scripts/run.sh -O 4` → `AGREE`); the puzzle examples are
kept as tests, plus the hidden-conflict case `r?b` and random barcodes compared with a brute-force `Fits`.

The generated table below has the speed-up of every phase; the charts draw each language's baseline result as a
translucent ghost bar behind the solid optimized bar.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-08T09:56:58+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.18.66+.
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
| C# (AOT) | 14.00 | 17.38 | 5.06 | 36.44 | 1.75 ± 0.69 | 1.20 | 3.6 |
| C# (JIT) | 14.58 | 17.73 | 4.57 | 36.88 | 30.18 ± 3.96 | 26.54 | 27.0 |
| C++ | 4.36 | 8.86 | 4.52 | 17.73 | 1.12 ± 0.16 | 0.78 | 3.8 |
| Go | 16.68 | 36.65 | 8.92 | 62.25 | 1.33 ± 0.23 | 0.92 | 2.2 |
| Rust | 4.07 | 7.09 | 3.89 | 15.06 | 0.67 ± 0.14 | 0.45 | 2.1 |
| Python | 107.5 | 604.3 | 397.2 | 1109.1 | 12.27 ± 1.10 | 10.92 | 9.9 |
| Haskell | 179.3 | 107.8 | 185.2 | 472.3 | 2.39 ± 0.32 | 1.73 | 5.2 |

### Optimized vs baseline

Speed-up = baseline time / optimized time of the same language (same machine, same protocol; the baseline numbers are those in [`day04/bench/results.json`](../../day04/bench/results.json)). Points are scored separately within each set.

| Implementation | Baseline total, µs | Optimized total, µs | Speed-up | Parse | Part 1 | Part 2 | Peak RSS, MB (baseline → optimized) | Day points (baseline → optimized) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| C# (AOT) | 464.2 | 36.44 | **12.7×** (−92%) | 6.7× | 10.8× | 36.1× | 3.9 → 3.6 | 0 → 0 |
| C# (JIT) | 428.7 | 36.88 | **11.6×** (−91%) | 6.1× | 10.5× | 33.7× | 27.6 → 27.0 | −0.75 → −1 |
| C++ | 493.2 | 17.73 | **27.8×** (−96%) | 23.5× | 18.4× | 50.4× | 3.8 → 3.8 | 0 → 0 |
| Go | 406.2 | 62.25 | **6.5×** (−85%) | 4.6× | 4.1× | 20.2× | 2.2 → 2.2 | +1.5 → 0 |
| Rust | 425.0 | 15.06 | **28.2×** (−96%) | 28.8× | 20.4× | 42.0× | 2.3 → 2.1 | +0.25 → +2 |
| Python | 4413.8 | 1109.1 | **4.0×** (−75%) | 1.0× | 5.1× | 3.1× | 8.8 → 9.9 | −1 → −1 |
| Haskell | 2687.6 | 472.3 | **5.7×** (−82%) | 4.7× | 9.6× | 4.4× | 9.2 → 5.2 | 0 → 0 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.
**Ghosts:** the translucent bar behind each solid bar is the same language's *baseline* result (idiomatic set, [`day04`](../../day04/README.md)); the label shows the optimized value and its change vs the baseline.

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
    title "Optimized day 4: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 0.036 (−92%)", "C# (JIT) 0.037 (−91%)", "C++ 0.018 (−96%)", "Go 0.062 (−85%)", "Rust 0.015 (−96%)", "Python 1.11 (−75%)", "Haskell 0.47 (−82%)"]
    y-axis "time, ms" 0 --> 6
    bar [0.46, 0.43, 0.49, 0.41, -6, -6, 2.69]
    bar [-6, -6, -6, -6, 0.42, -6, -6]
    bar [-6, -6, -6, -6, -6, 4.41, -6]
    bar [0.036, 0.037, 0.018, 0.062, -6, -6, 0.47]
    bar [-6, -6, -6, -6, 0.015, -6, -6]
    bar [-6, -6, -6, -6, -6, 1.11, -6]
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
    title "Optimized day 4: parse, in-process median (µs)"
    x-axis ["C# (AOT) 14 (−85%)", "C# (JIT) 14.6 (−84%)", "C++ 4.36 (−96%)", "Go 16.7 (−78%)", "Rust 4.07 (−97%)", "Python 107.5 (+2%)", "Haskell 179.3 (−79%)"]
    y-axis "time, µs" 0 --> 1000
    bar [93.9, 88.4, 102.3, 77.0, -1000, 105.8, -1000]
    bar [-1000, -1000, -1000, -1000, 117.1, -1000, -1000]
    bar [-1000, -1000, -1000, -1000, -1000, -1000, 837.4]
    bar [14.0, 14.6, 4.36, 16.7, -1000, 107.5, -1000]
    bar [-1000, -1000, -1000, -1000, 4.07, -1000, -1000]
    bar [-1000, -1000, -1000, -1000, -1000, -1000, 179.3]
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
    title "Optimized day 4: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 17.4 (−91%)", "C# (JIT) 17.7 (−90%)", "C++ 8.86 (−95%)", "Go 36.6 (−75%)", "Rust 7.09 (−95%)", "Python 604.3 (−80%)", "Haskell 107.8 (−90%)"]
    y-axis "time, µs" 0 --> 4000
    bar [187.6, 186.3, 163.3, 148.9, -4000, -4000, 1035.8]
    bar [-4000, -4000, -4000, -4000, 144.4, -4000, -4000]
    bar [-4000, -4000, -4000, -4000, -4000, 3061.4, -4000]
    bar [17.4, 17.7, 8.86, 36.6, -4000, -4000, 107.8]
    bar [-4000, -4000, -4000, -4000, 7.09, -4000, -4000]
    bar [-4000, -4000, -4000, -4000, -4000, 604.3, -4000]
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
    title "Optimized day 4: part 2, in-process median (µs)"
    x-axis ["C# (AOT) 5.06 (−97%)", "C# (JIT) 4.57 (−97%)", "C++ 4.52 (−98%)", "Go 8.92 (−95%)", "Rust 3.89 (−98%)", "Python 397.2 (−68%)", "Haskell 185.2 (−77%)"]
    y-axis "time, µs" 0 --> 2000
    bar [182.7, 154.0, 227.6, 180.3, -2000, -2000, 814.4]
    bar [-2000, -2000, -2000, -2000, 163.4, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 1246.6, -2000]
    bar [5.06, 4.57, 4.52, 8.92, -2000, -2000, 185.2]
    bar [-2000, -2000, -2000, -2000, 3.89, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 397.2, -2000]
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
    title "Optimized day 4: whole process, mean (ms)"
    x-axis ["C# (AOT) 1.75 (−32%)", "C# (JIT) 30.2 (−9%)", "C++ 1.12 (−40%)", "Go 1.33 (−28%)", "Rust 0.67 (−50%)", "Python 12.3 (−23%)", "Haskell 2.39 (−66%)"]
    y-axis "time, ms" 0 --> 40
    bar [2.57, -40, 1.87, 1.84, -40, 16.0, 6.99]
    bar [-40, -40, -40, -40, 1.36, -40, -40]
    bar [-40, 33.0, -40, -40, -40, -40, -40]
    bar [1.75, -40, 1.12, 1.33, -40, 12.3, 2.39]
    bar [-40, -40, -40, -40, 0.67, -40, -40]
    bar [-40, 30.2, -40, -40, -40, -40, -40]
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
    title "Optimized day 4: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.6 (−6%)", "C# (JIT) 27 (−2%)", "C++ 3.8 (−1%)", "Go 2.2 (+0%)", "Rust 2.1 (−10%)", "Python 9.9 (+12%)", "Haskell 5.2 (−44%)"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [3.9, -40, 3.8, 2.2, -40, 8.8, 9.2]
    bar [-40, -40, -40, -40, 2.3, -40, -40]
    bar [-40, 27.6, -40, -40, -40, -40, -40]
    bar [3.6, -40, 3.8, 2.2, -40, 9.9, 5.2]
    bar [-40, -40, -40, -40, 2.1, -40, -40]
    bar [-40, 27.0, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [optimized leaderboard in the root README](../../README.md#optimized-leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 36.44 | 0 | 0 | 0 | **0** | 3.6 | **0** | **0** |
| C# (JIT) | 36.88 | 0 | 0 | 0 | **0** | 27.0 | **−1** | **−1** |
| C++ | 17.73 | 0 | 0 | 0 | **0** | 3.8 | **0** | **0** |
| Go | 62.25 | 0 | 0 | 0 | **0** | 2.2 | **0** | **0** |
| Rust | 15.06 | +0.25 | +0.25 | +0.5 | **+1** | 2.1 | **+1** | **+2** |
| Python | 1109.1 | −0.25 | −0.25 | −0.5 | **−1** | 9.9 | **0** | **−1** |
| Haskell | 472.3 | 0 | 0 | 0 | **0** | 5.2 | **0** | **0** |

<!-- BENCH:END -->
