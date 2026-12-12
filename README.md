# Advent of Code 2026 – C#, C++, Go, Rust, Python and Haskell

Solutions for [Advent of Code 2026](https://adventofcode.com/2026) (12 days), each puzzle solved six times –
in **C# (.NET 10; measured both as Native AOT and as a normal JIT build)**, **C++23**, **Go**, **Rust**, **Python 3**
and **Haskell (GHC)** – in the idiomatic style of each language, with
reproducible benchmarks rendered as Mermaid charts. A second, separately scored **optimized set** in
[`optimized/`](optimized/README.md) solves the same puzzles in the same seven variants with one goal – the lowest
run time (SIMD, SWAR, better algorithms, native CPU targets) – and compares every language with its own baseline.

<!-- INDEX:START -->
| Day | Puzzle | Stars | Fastest in-process (parse+P1+P2) | Fastest process (mean) | Details |
|---:|---|:---:|---|---|---|
| 1 | [Dusty Shed](https://adventofcode.com/2026/day/1) | ⭐⭐ | C++ – 49.5 µs | Rust – 0.86 ms | [day01](day01/README.md) |
| 2 | [Fulminating Farmland](https://adventofcode.com/2026/day/2) | ⭐⭐ | Rust – 1.9 µs | Rust – 0.68 ms | [day02](day02/README.md) |
| 3 | [Foggy Forest](https://adventofcode.com/2026/day/3) | ⭐⭐ | C# (JIT) – 6.68 ms | Rust – 9.46 ms | [day03](day03/README.md) |
| 4 | [Perilous Pier](https://adventofcode.com/2026/day/4) | ⭐⭐ | Go – 406.2 µs | Rust – 1.36 ms | [day04](day04/README.md) |
| 5 | [Rhythmic Factory](https://adventofcode.com/2026/day/5) | ⭐⭐ | C++ – 641.4 µs | Rust – 1.99 ms | [day05](day05/README.md) |
| 6 | [Obscured Airfield](https://adventofcode.com/2026/day/6) | ⭐⭐ | C++ – 280.2 µs | Rust – 1.23 ms | [day06](day06/README.md) |
| 7 | [Lava Flows](https://adventofcode.com/2026/day/7) | ⭐⭐ | C++ – 4.64 ms | C++ – 6.11 ms | [day07](day07/README.md) |
| 8 | [Word Pass](https://adventofcode.com/2026/day/8) | ⭐⭐ | C++ – 1.2 µs | Rust – 0.63 ms | [day08](day08/README.md) |
| 9 | [Peaceful Parlor](https://adventofcode.com/2026/day/9) | ⭐⭐ | C++ – 4.52 ms | Rust – 6.11 ms | [day09](day09/README.md) |
| 10 | [Icy Expanse](https://adventofcode.com/2026/day/10) | ⭐⭐ | Rust – 45.89 ms | Rust – 54.03 ms | [day10](day10/README.md) |
| 11 | [Sprawling Warehouse](https://adventofcode.com/2026/day/11) | ⭐⭐ | Rust – 7.59 ms | Rust – 8.18 ms | [day11](day11/README.md) |
| 12 | [Unfathomable Workshop](https://adventofcode.com/2026/day/12) | ⭐⭐ | Rust – 36.32 ms | Rust – 36.83 ms | [day12](day12/README.md) |
<!-- INDEX:END -->

## Leaderboard

Every day the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell) compete in two separate
categories:

* **Speed** (in-process medians, weighted): best part 1 time +0.25 / worst −0.25, best part 2 time +0.25 / worst −0.25,
  best total parse + part 1 + part 2 +0.5 / worst −0.5 – so at most ±1 per day;
* **Memory** (peak RSS of the whole process): best 🟩 +1, worst 🟥 −1.

Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to 0.1 MB) and
tied winners/losers share the weight equally. The table below is generated from `dayNN/bench/results.json`
by `scripts/leaderboard.py` (run by `scripts/update_index.py`).

<!-- LEADERBOARD:START -->
| # | Implementation | Speed | Memory | **Total** |
|--:|---|--:|--:|--:|
| 1 | Rust 🟩 | +4 | +10.5 | **+14.5** |
| 2 | C++ | +5.25 | 0 | **+5.25** |
| 3 | Go | +1 | +1.5 | **+2.5** |
| 4 | C# (AOT) | 0 | 0 | **0** |
| 5 | Haskell | −3 | −1 | **−4** |
| 6 | C# (JIT) | +1.5 | −9.5 | **−8** |
| 7 | Python 🟥 | −8.75 | −1.5 | **−10.25** |

Per day (each cell: speed points / memory points):

| Day | C# (AOT) | C# (JIT) | C++ | Go | Rust | Python | Haskell |
|---|---:|---:|---:|---:|---:|---:|---:|
| [1. Dusty Shed](day01/README.md) | 0 / 0 | 0 / −1 | +1 / 0 | 0 / 0 | 0 / +1 | 0 / 0 | −1 / 0 |
| [2. Fulminating Farmland](day02/README.md) | 0 / 0 | 0 / −1 | 0 / 0 | 0 / +0.5 | +1 / +0.5 | −1 / 0 | 0 / 0 |
| [3. Foggy Forest](day03/README.md) | 0 / 0 | +1 / −1 | 0 / 0 | 0 / 0 | 0 / +1 | −1 / 0 | 0 / 0 |
| [4. Perilous Pier](day04/README.md) | 0 / 0 | +0.25 / −1 | 0 / 0 | +0.5 / +1 | +0.25 / 0 | −1 / 0 | 0 / 0 |
| [5. Rhythmic Factory](day05/README.md) | 0 / 0 | +0.25 / −1 | +0.75 / 0 | 0 / 0 | 0 / +1 | 0 / 0 | −1 / 0 |
| [6. Obscured Airfield](day06/README.md) | 0 / 0 | 0 / −1 | +1 / 0 | 0 / 0 | 0 / +1 | 0 / 0 | −1 / 0 |
| [7. Lava Flows](day07/README.md) | 0 / 0 | 0 / −1 | +0.75 / 0 | +0.25 / 0 | 0 / +1 | −1 / 0 | 0 / 0 |
| [8. Word Pass](day08/README.md) | 0 / 0 | 0 / −1 | +1 / 0 | 0 / 0 | 0 / +1 | −1 / 0 | 0 / 0 |
| [9. Peaceful Parlor](day09/README.md) | 0 / 0 | 0 / −1 | +0.75 / 0 | 0 / 0 | +0.25 / +1 | −1 / 0 | 0 / 0 |
| [10. Icy Expanse](day10/README.md) | 0 / 0 | 0 / −0.5 | 0 / 0 | 0 / 0 | +1 / +1 | −1 / −0.5 | 0 / 0 |
| [11. Sprawling Warehouse](day11/README.md) | 0 / 0 | 0 / 0 | 0 / 0 | +0.25 / 0 | +0.75 / +1 | −1 / −1 | 0 / 0 |
| [12. Unfathomable Workshop](day12/README.md) | 0 / 0 | 0 / 0 | 0 / 0 | 0 / 0 | +0.75 / +1 | −0.75 / 0 | 0 / −1 |
<!-- LEADERBOARD:END -->

## Optimized leaderboard

The [optimized set](optimized/README.md) (`optimized/dayNN/`) is scored with exactly the same rules, but only among
the optimized implementations. **Δ vs baseline** is the language's optimized points minus its baseline points over
the same days; **speed-up** is baseline time / optimized time of the same language for the scored in-process total
(geometric mean over the days). Per-day details, ghost charts (the baseline result drawn as a translucent bar behind
each optimized bar) and explanations are in `optimized/dayNN/README.md`. Generated from
`optimized/dayNN/bench/results.json` by `scripts/leaderboard.py`.

<!-- OPT-LEADERBOARD:START -->
| # | Implementation | Speed | Memory | **Total** | Δ points vs baseline | Speed-up vs baseline (geo-mean) |
|--:|---|--:|--:|--:|--:|--:|
| 1 | Rust 🟩 | +4 | +6.5 | **+10.5** | −4 (baseline +14.5) | 20.3× |
| 2 | C++ | +7.5 | 0 | **+7.5** | +2.25 (baseline +5.25) | 21.9× |
| 3 | Go | 0 | +5.5 | **+5.5** | +3 (baseline +2.5) | 16.2× |
| 4 | C# (AOT) | 0 | 0 | **0** | 0 (baseline 0) | 21.2× |
| 5 | Haskell | −0.25 | 0 | **−0.25** | +3.75 (baseline −4) | 31.5× |
| 6 | C# (JIT) | +0.25 | −11 | **−10.75** | −2.75 (baseline −8) | 18.3× |
| 7 | Python 🟥 | −11.5 | −1 | **−12.5** | −2.25 (baseline −10.25) | 8.7× |

Per day (each cell: speed points / memory points):

| Day | C# (AOT) | C# (JIT) | C++ | Go | Rust | Python | Haskell |
|---|---:|---:|---:|---:|---:|---:|---:|
| [1. Dusty Shed](optimized/day01/README.md) | 0 / 0 | 0 / −1 | +1 / 0 | 0 / +1 | 0 / 0 | −1 / 0 | 0 / 0 |
| [2. Fulminating Farmland](optimized/day02/README.md) | 0 / 0 | 0 / −1 | +0.75 / 0 | 0 / +1 | +0.25 / 0 | −0.75 / 0 | −0.25 / 0 |
| [3. Foggy Forest](optimized/day03/README.md) | 0 / 0 | 0 / −1 | 0 / 0 | 0 / +1 | +1 / 0 | −1 / 0 | 0 / 0 |
| [4. Perilous Pier](optimized/day04/README.md) | 0 / 0 | 0 / −1 | 0 / 0 | 0 / 0 | +1 / +1 | −1 / 0 | 0 / 0 |
| [5. Rhythmic Factory](optimized/day05/README.md) | 0 / 0 | 0 / −1 | +1 / 0 | 0 / 0 | 0 / +1 | −1 / 0 | 0 / 0 |
| [6. Obscured Airfield](optimized/day06/README.md) | 0 / 0 | +0.25 / −1 | +0.25 / 0 | 0 / +0.5 | +0.5 / +0.5 | −1 / 0 | 0 / 0 |
| [7. Lava Flows](optimized/day07/README.md) | 0 / 0 | 0 / −1 | 0 / 0 | 0 / 0 | +1 / +1 | −1 / 0 | 0 / 0 |
| [8. Word Pass](optimized/day08/README.md) | 0 / 0 | 0 / −1 | +1 / 0 | 0 / +1 | 0 / 0 | −1 / 0 | 0 / 0 |
| [9. Peaceful Parlor](optimized/day09/README.md) | 0 / 0 | 0 / −1 | +1 / 0 | 0 / 0 | 0 / +1 | −1 / 0 | 0 / 0 |
| [10. Icy Expanse](optimized/day10/README.md) | 0 / 0 | 0 / −1 | +0.75 / 0 | 0 / 0 | +0.25 / +1 | −1 / 0 | 0 / 0 |
| [11. Sprawling Warehouse](optimized/day11/README.md) | 0 / 0 | 0 / 0 | +1 / 0 | 0 / +1 | 0 / 0 | −1 / −1 | 0 / 0 |
| [12. Unfathomable Workshop](optimized/day12/README.md) | 0 / 0 | 0 / −1 | +0.75 / 0 | 0 / 0 | 0 / +1 | −0.75 / 0 | 0 / 0 |

Speed-up of the scored in-process time (parse + part 1 + part 2) vs the same language's baseline:

| Day | C# (AOT) | C# (JIT) | C++ | Go | Rust | Python | Haskell |
|---|---:|---:|---:|---:|---:|---:|---:|
| [1. Dusty Shed](optimized/day01/README.md) | 64.0× | 46.3× | 50.1× | 55.5× | 50.5× | 3.3× | 211× |
| [2. Fulminating Farmland](optimized/day02/README.md) | 51.6× | 31.3× | 18.9× | 4.2× | 9.1× | 11.0× | 6.7× |
| [3. Foggy Forest](optimized/day03/README.md) | 26.6× | 21.5× | 29.6× | 30.0× | 25.1× | 6.6× | 42.9× |
| [4. Perilous Pier](optimized/day04/README.md) | 12.7× | 11.6× | 27.8× | 6.5× | 28.2× | 4.0× | 5.7× |
| [5. Rhythmic Factory](optimized/day05/README.md) | 4.3× | 4.1× | 9.5× | 7.5× | 14.3× | 2.7× | 24.7× |
| [6. Obscured Airfield](optimized/day06/README.md) | 9.0× | 8.5× | 12.2× | 8.3× | 14.8× | 3.5× | 106× |
| [7. Lava Flows](optimized/day07/README.md) | 41.5× | 39.8× | 40.6× | 50.3× | 79.5× | 11.1× | 10.0× |
| [8. Word Pass](optimized/day08/README.md) | 4.6× | 4.5× | 3.9× | 3.2× | 4.2× | 7.4× | 8.7× |
| [9. Peaceful Parlor](optimized/day09/README.md) | 23.2× | 28.0× | 21.9× | 14.7× | 19.5× | 149× | 163× |
| [10. Icy Expanse](optimized/day10/README.md) | 30.8× | 30.0× | 40.0× | 32.6× | 32.9× | 17.3× | 11.5× |
| [11. Sprawling Warehouse](optimized/day11/README.md) | 49.0× | 26.9× | 36.4× | 42.3× | 18.1× | 6.5× | 108× |
| [12. Unfathomable Workshop](optimized/day12/README.md) | 28.5× | 27.7× | 26.8× | 33.8× | 18.1× | 14.8× | 58.5× |
| **geo-mean** | **21.2×** | **18.3×** | **21.9×** | **16.2×** | **20.3×** | **8.7×** | **31.5×** |
<!-- OPT-LEADERBOARD:END -->

Every `dayNN/README.md` contains the problem summary (in my own words), the approach, per-language implementation
notes and differences, results and benchmark tables/charts.

## Layout

```
dayNN/
  README.md          problem summary, approach, language notes, results, benchmarks (+ mermaid charts)
  csharp/            DayNN.csproj (PublishAot=true; also built with PublishAot=false as the "csharp-jit" variant), Program.cs (CLI + bench harness), Solution.cs, SelfTest.cs
  cpp/               CMakeLists.txt (C++23, -O3), main.cpp (CLI + bench harness), solution.{hpp,cpp}, tests.cpp
  go/                go.mod, main.go (CLI + bench harness), solution.go, solution_test.go
  rust/              Cargo.toml (release, opt-level 3, no crates), src/main.rs (CLI + bench harness), src/solution.rs (+ unit tests)
  python/            main.py (CLI + bench harness), solution.py, test_solution.py (unittest)
  haskell/           Main.hs (CLI + bench harness, -O2), Solution.hs, SelfTest.hs
  bench/             results.json (raw numbers incl. peak memory + machine info), chart-*.mmd (mermaid sources)
template/            skeleton copied by scripts/new-day.sh
optimized/           the optimized set: README.md (rules, build flags, techniques), template/, dayNN/ (same layout)
scripts/             fetch, build, test, run, submit, bench, report, render, index helpers
docs/WORKFLOW.md     the exact per-day procedure
```

Every binary has the same command-line contract:

```
dayNN <input>              prints "part1: <answer>" and "part2: <answer>"
dayNN <input> --bench N    additionally prints "bench iters=N parse_ns=… part1_ns=… part2_ns=…" (medians)
dayNN --self-test          (C# / C++ / Haskell) runs the puzzle examples; Go, Rust, Python use go test / cargo test / unittest
```

## Quick start

```bash
export AOC_SESSION=...            # adventofcode.com session cookie (never committed)
scripts/fetch.sh 3                # puzzle page -> .private/, input -> inputs/ (both git-ignored)
scripts/build.sh 3                # C# (Native AOT and JIT), Release C++, Go, Rust, Python, Haskell
scripts/test.sh 3                 # examples in all languages
scripts/run.sh 3                  # run all variants, verify the answers agree
scripts/bench.sh 3 && python3 scripts/report.py 03 && scripts/render.sh 3
# the same with -O for the optimized set (run.sh -O also checks the answers against the baseline)
scripts/build.sh -O 3 && scripts/test.sh -O 3 && scripts/run.sh -O 3 && scripts/bench.sh -O 3
python3 scripts/report.py -O 03 && scripts/render.sh -O 3 && python3 scripts/update_index.py
```

Requirements: .NET SDK 10 (+ `clang`, `zlib1g-dev` for Native AOT), g++ ≥ 14 (+ gcc for the memory launcher) and CMake ≥ 3.25, Go ≥ 1.24,
Rust stable (cargo), Python ≥ 3.11, GHC ≥ 9.6 (boot packages only), `hyperfine`, Python 3 with Pillow, and `@mermaid-js/mermaid-cli` for PNG rendering.

## Inputs

Following the [Advent of Code policy](https://adventofcode.com/2026/about), puzzle inputs and puzzle texts are
**not** committed (`inputs/` and `.private/` are git-ignored). Unit tests only use the short examples from the
puzzle statements.
