# Optimized day 5: Rhythmic Factory

[Puzzle page](https://adventofcode.com/2026/day/5) · Baseline (idiomatic) solutions and the problem statement in
my own words: [`day05`](../../day05/README.md) · Rules and build flags of the optimized set:
[`optimized/README.md`](../README.md)

## Where the baseline spends its time

The microwave has 9 buttons; part 1 is a BFS of depth 3 from 0, part 2 a BFS over all values a four-digit screen
can show (0..9999). Part 2 is everything: C++ 636 µs, C# JIT 799, C# AOT 935, Rust 997, Go 1 200 µs, Python 10.7 ms,
Haskell 22.2 ms. Per (value, button) pair the baseline dispatches on the button kind and, for `A->B` and `oct`,
goes through the decimal string (`to_string` / `ToString` / `show`) and back; the `seen` set is a hash set.

## Optimizations

1. **Buttons pre-digested into integer arithmetic at parse time.** Append = `v · 10^k + A`; division by a constant
   = multiply-shift with a magic number (`(v · ⌈2^40 / A⌉) >> 40`, exact for `v < 2^24`); octal = digit extraction
   with shifts (`(v & 7) + 10·(v >> 3 & 7) + …`); digit replacement `A->B` = `v + (B − A) · Σ 10^i` over the positions
   that hold `A`. No strings anywhere.
2. **Layered BFS, one tight loop per button.** Instead of "for every value, for every button, switch", each button
   is applied to the whole current layer in its own loop, which the compilers auto-vectorise for append, multiply and
   divide.
3. **Branch-free insertion.** Results go through a byte `seen[10001]` table whose extra slot 10000 (every refused
   press > 9999 is clamped there) is permanently set: `order[n] = w; n += !seen[w]; seen[w] = 1`.
4. **Part 1** (≤ 1 + 9 + 81 + 729 values) uses a tiny open-addressing set on the stack instead of a hash set:
   C++ 4.96 → 0.73 µs, Rust 5.73 → 0.85 µs.

### Per language

| Variant | Parse | Part 1 | Part 2 | Total (baseline → optimized) |
|---|---|---|---|---|
| C++ | token scan, buttons → (kind, scale, magic, mask) | stack open-addressing set | per-button layer loops, branch-free `seen` | 641 → 67.8 µs (9.5×) |
| Rust | same | same | same | 1 000 → 70.2 µs (14×) |
| C# (AOT / JIT) | same | same | same, `Unsafe.Add` indexing | AOT 943 → 220 µs (4.3×), JIT 806 → 197 µs (4.1×) |
| Go | same | same | same | 1 210 → 160 µs (7.5×) |
| Python | regex-free token split | | whole layers through C-level `map(mul/floordiv, layer, repeat(A))`, `oct` via a constant table, `A->B` via `methodcaller('replace')` on a constant table of decimal strings; `new = set(results) − seen` | 10.8 → 4.04 ms (2.7×) |
| Haskell | | `IntSet` | BFS in `ST` with an unboxed `seen` array and an unboxed queue, digit arithmetic instead of `show`/`read` | 22.3 ms → 901 µs (25×) |

### What did not work / limits

* C# and Go use the same layer loops but stay 2–3× behind C++/Rust in part 2 (C# 190–214 µs, Go 157 µs vs
  67–69 µs): neither the RyuJIT/ILC nor the Go compiler auto-vectorises the per-button loops, and every array access
  still pays a bounds check where the loop shape hides the range from the compiler.
* Python cannot avoid creating an `int` object per result; set algebra in C is the floor here (2.7×).

## Correctness

All seven variants print the same answers as the baseline (`scripts/run.sh -O 5` → `AGREE`); the puzzle examples are
kept as tests, and the C++ tests also compare against a plain-semantics BFS on the two-button example.

The generated table below has the speed-up of every phase; the charts draw each language's baseline result as a
translucent ghost bar behind the solid optimized bar.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-08T09:57:31+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.18.66+.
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
| C# (AOT) | 0.961 | 5.66 | 213.8 | 220.4 | 1.94 ± 0.27 | 1.42 | 3.7 |
| C# (JIT) | 1.06 | 5.77 | 190.1 | 197.0 | 31.78 ± 3.23 | 28.31 | 27.9 |
| C++ | 0.212 | 0.733 | 66.86 | 67.81 | 1.16 ± 0.35 | 0.83 | 3.8 |
| Go | 0.997 | 2.43 | 157.0 | 160.4 | 1.57 ± 0.32 | 1.08 | 2.2 |
| Rust | 0.259 | 0.852 | 69.04 | 70.15 | 0.76 ± 0.15 | 0.48 | 2.0 |
| Python | 16.12 | 39.90 | 3983.2 | 4039.3 | 15.24 ± 1.67 | 13.42 | 10.9 |
| Haskell | 5.87 | 5.69 | 889.6 | 901.1 | 2.84 ± 0.32 | 2.10 | 5.3 |

### Optimized vs baseline

Speed-up = baseline time / optimized time of the same language (same machine, same protocol; the baseline numbers are those in [`day05/bench/results.json`](../../day05/bench/results.json)). Points are scored separately within each set.

| Implementation | Baseline total, µs | Optimized total, µs | Speed-up | Parse | Part 1 | Part 2 | Peak RSS, MB (baseline → optimized) | Day points (baseline → optimized) |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| C# (AOT) | 942.7 | 220.4 | **4.3×** (−77%) | 3.0× | 0.8× | 4.4× | 4.5 → 3.7 | 0 → 0 |
| C# (JIT) | 805.6 | 197.0 | **4.1×** (−76%) | 2.6× | 0.7× | 4.2× | 32.1 → 27.9 | −0.75 → −1 |
| C++ | 641.4 | 67.81 | **9.5×** (−89%) | 2.1× | 6.8× | 9.5× | 3.7 → 3.8 | +0.75 → +1 |
| Go | 1209.6 | 160.4 | **7.5×** (−87%) | 3.3× | 4.0× | 7.6× | 2.7 → 2.2 | 0 → 0 |
| Rust | 1003.6 | 70.15 | **14.3×** (−93%) | 2.0× | 6.7× | 14.4× | 2.1 → 2.0 | +1 → +1 |
| Python | 10755.6 | 4039.3 | **2.7×** (−62%) | 0.7× | 0.9× | 2.7× | 12.2 → 10.9 | 0 → −1 |
| Haskell | 22251.5 | 901.1 | **24.7×** (−96%) | 1.5× | 8.7× | 24.9× | 8.3 → 5.3 | −1 → 0 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.
**Ghosts:** the translucent bar behind each solid bar is the same language's *baseline* result (idiomatic set, [`day05`](../../day05/README.md)); the label shows the optimized value and its change vs the baseline.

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
    title "Optimized day 5: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 0.22 (−77%)", "C# (JIT) 0.2 (−76%)", "C++ 0.068 (−89%)", "Go 0.16 (−87%)", "Rust 0.07 (−93%)", "Python 4.04 (−62%)", "Haskell 0.9 (−96%)"]
    y-axis "time, ms" 0 --> 30
    bar [0.94, 0.81, -30, 1.21, 1.0, -30, 22.3]
    bar [-30, -30, 0.64, -30, -30, -30, -30]
    bar [-30, -30, -30, -30, -30, 10.8, -30]
    bar [0.22, 0.2, -30, 0.16, 0.07, -30, 0.9]
    bar [-30, -30, 0.068, -30, -30, -30, -30]
    bar [-30, -30, -30, -30, -30, 4.04, -30]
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
    title "Optimized day 5: parse, in-process median (µs)"
    x-axis ["C# (AOT) 0.96 (−67%)", "C# (JIT) 1.06 (−62%)", "C++ 0.21 (−52%)", "Go 1 (−70%)", "Rust 0.26 (−49%)", "Python 16.1 (+40%)", "Haskell 5.87 (−32%)"]
    y-axis "time, µs" 0 --> 20
    bar [2.91, 2.81, -20, 3.3, 0.51, -20, 8.67]
    bar [-20, -20, 0.44, -20, -20, -20, -20]
    bar [-20, -20, -20, -20, -20, 11.5, -20]
    bar [0.96, 1.06, -20, 1.0, 0.26, -20, 5.87]
    bar [-20, -20, 0.21, -20, -20, -20, -20]
    bar [-20, -20, -20, -20, -20, 16.1, -20]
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
    title "Optimized day 5: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 5.66 (+19%)", "C# (JIT) 5.77 (+39%)", "C++ 0.73 (−85%)", "Go 2.43 (−75%)", "Rust 0.85 (−85%)", "Python 39.9 (+17%)", "Haskell 5.69 (−88%)"]
    y-axis "time, µs" 0 --> 60
    bar [4.76, 4.14, -60, 9.75, 5.73, -60, 49.2]
    bar [-60, -60, 4.96, -60, -60, -60, -60]
    bar [-60, -60, -60, -60, -60, 34.1, -60]
    bar [5.66, 5.77, -60, 2.43, 0.85, -60, 5.69]
    bar [-60, -60, 0.73, -60, -60, -60, -60]
    bar [-60, -60, -60, -60, -60, 39.9, -60]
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
    title "Optimized day 5: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 0.21 (−77%)", "C# (JIT) 0.19 (−76%)", "C++ 0.067 (−89%)", "Go 0.16 (−87%)", "Rust 0.069 (−93%)", "Python 3.98 (−63%)", "Haskell 0.89 (−96%)"]
    y-axis "time, ms" 0 --> 30
    bar [0.94, 0.8, -30, 1.2, 1.0, -30, 22.2]
    bar [-30, -30, 0.64, -30, -30, -30, -30]
    bar [-30, -30, -30, -30, -30, 10.7, -30]
    bar [0.21, 0.19, -30, 0.16, 0.069, -30, 0.89]
    bar [-30, -30, 0.067, -30, -30, -30, -30]
    bar [-30, -30, -30, -30, -30, 3.98, -30]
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
    title "Optimized day 5: whole process, mean (ms)"
    x-axis ["C# (AOT) 1.94 (−41%)", "C# (JIT) 31.8 (−34%)", "C++ 1.16 (−42%)", "Go 1.57 (−50%)", "Rust 0.76 (−62%)", "Python 15.2 (−64%)", "Haskell 2.84 (−89%)"]
    y-axis "time, ms" 0 --> 60
    bar [3.31, -60, 1.99, 3.16, -60, 41.8, 26.9]
    bar [-60, -60, -60, -60, 1.99, -60, -60]
    bar [-60, 48.1, -60, -60, -60, -60, -60]
    bar [1.94, -60, 1.16, 1.57, -60, 15.2, 2.84]
    bar [-60, -60, -60, -60, 0.76, -60, -60]
    bar [-60, 31.8, -60, -60, -60, -60, -60]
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
    title "Optimized day 5: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.7 (−18%)", "C# (JIT) 27.9 (−13%)", "C++ 3.8 (+2%)", "Go 2.2 (−19%)", "Rust 2 (−5%)", "Python 10.9 (−11%)", "Haskell 5.3 (−36%)"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [4.5, -40, 3.7, 2.7, -40, 12.2, 8.3]
    bar [-40, -40, -40, -40, 2.1, -40, -40]
    bar [-40, 32.1, -40, -40, -40, -40, -40]
    bar [3.7, -40, 3.8, 2.2, -40, 10.9, 5.3]
    bar [-40, -40, -40, -40, 2.0, -40, -40]
    bar [-40, 27.9, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [optimized leaderboard in the root README](../../README.md#optimized-leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 220.4 | 0 | 0 | 0 | **0** | 3.7 | **0** | **0** |
| C# (JIT) | 197.0 | 0 | 0 | 0 | **0** | 27.9 | **−1** | **−1** |
| C++ | 67.81 | +0.25 | +0.25 | +0.5 | **+1** | 3.8 | **0** | **+1** |
| Go | 160.4 | 0 | 0 | 0 | **0** | 2.2 | **0** | **0** |
| Rust | 70.15 | 0 | 0 | 0 | **0** | 2.0 | **+1** | **+1** |
| Python | 4039.3 | −0.25 | −0.25 | −0.5 | **−1** | 10.9 | **0** | **−1** |
| Haskell | 901.1 | 0 | 0 | 0 | **0** | 5.3 | **0** | **0** |

<!-- BENCH:END -->
