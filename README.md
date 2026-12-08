# Advent of Code 2026 – C#, C++, Go, Rust, Python and Haskell

Solutions for [Advent of Code 2026](https://adventofcode.com/2026) (12 days), each puzzle solved six times –
in **C# (.NET 10; measured both as Native AOT and as a normal JIT build)**, **C++23**, **Go**, **Rust**, **Python 3**
and **Haskell (GHC)** – in the idiomatic style of each language, with
reproducible benchmarks rendered as Mermaid charts. A day may also include an extra performance-focused
variant (for example `day01/go-fast`); build, test, run and bench scripts pick those up automatically.

<!-- INDEX:START -->
| Day | Puzzle | Stars | Fastest in-process (parse+P1+P2) | Fastest process (mean) | Details |
|---:|---|:---:|---|---|---|
| 1 | [Dusty Shed](https://adventofcode.com/2026/day/1) | ⭐⭐ | Go (fast) – 25.0 µs | Rust – 0.86 ms | [day01](day01/README.md) |
| 2 | [Fulminating Farmland](https://adventofcode.com/2026/day/2) | ⭐⭐ | Rust – 1.9 µs | Rust – 0.68 ms | [day02](day02/README.md) |
| 3 | [Foggy Forest](https://adventofcode.com/2026/day/3) | ⭐⭐ | C# (JIT) – 6.68 ms | Rust – 9.46 ms | [day03](day03/README.md) |
| 4 | [Perilous Pier](https://adventofcode.com/2026/day/4) | ⭐⭐ | Go – 406.2 µs | Rust – 1.36 ms | [day04](day04/README.md) |
| 5 | [Rhythmic Factory](https://adventofcode.com/2026/day/5) | ⭐⭐ | C++ – 641.4 µs | Rust – 1.99 ms | [day05](day05/README.md) |
| 6 | [Obscured Airfield](https://adventofcode.com/2026/day/6) | ⭐⭐ | C++ – 280.2 µs | Rust – 1.23 ms | [day06](day06/README.md) |
| 7 | [Lava Flows](https://adventofcode.com/2026/day/7) | ⭐⭐ | C++ – 4.64 ms | C++ – 6.11 ms | [day07](day07/README.md) |
| 8 | [Word Pass](https://adventofcode.com/2026/day/8) | ⭐⭐ | C++ – 1.2 µs | Rust – 0.63 ms | [day08](day08/README.md) |
<!-- INDEX:END -->

## Leaderboard

Every day the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell) compete in two separate
categories:

* **Speed** (in-process medians, weighted): best part 1 time +0.25 / worst −0.25, best part 2 time +0.25 / worst −0.25,
  best total parse + part 1 + part 2 +0.5 / worst −0.5 – so at most ±1 per day;
* **Memory** (peak RSS of the whole process): best 🟩 +1, worst 🟥 −1.

Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to 0.1 MB) and
tied winners/losers share the weight equally. Extra optimised variants (day 1 "Go (fast)")
appear on the charts but are not scored. The table below is generated from `dayNN/bench/results.json`
by `scripts/leaderboard.py` (run by `scripts/update_index.py`).

<!-- LEADERBOARD:START -->
| # | Implementation | Speed | Memory | **Total** |
|--:|---|--:|--:|--:|
| 1 | Rust 🟩 | +1.25 | +6.5 | **+7.75** |
| 2 | C++ | +4.5 | 0 | **+4.5** |
| 3 | Go | +0.75 | +1.5 | **+2.25** |
| 4 | C# (AOT) | 0 | 0 | **0** |
| 5 | Haskell | −3 | 0 | **−3** |
| 6 | Python | −5 | 0 | **−5** |
| 7 | C# (JIT) 🟥 | +1.5 | −8 | **−6.5** |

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
<!-- LEADERBOARD:END -->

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
  go-fast/           optional performance-focused Go variant (same CLI); other go-* dirs work too
  bench/             results.json (raw numbers incl. peak memory + machine info), chart-*.mmd (mermaid sources)
template/            skeleton copied by scripts/new-day.sh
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
```

Requirements: .NET SDK 10 (+ `clang`, `zlib1g-dev` for Native AOT), g++ ≥ 14 (+ gcc for the memory launcher) and CMake ≥ 3.25, Go ≥ 1.24,
Rust stable (cargo), Python ≥ 3.11, GHC ≥ 9.6 (boot packages only), `hyperfine`, Python 3 with Pillow, and `@mermaid-js/mermaid-cli` for PNG rendering.

## Inputs

Following the [Advent of Code policy](https://adventofcode.com/2026/about), puzzle inputs and puzzle texts are
**not** committed (`inputs/` and `.private/` are git-ignored). Unit tests only use the short examples from the
puzzle statements.
