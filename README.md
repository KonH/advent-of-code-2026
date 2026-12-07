# Advent of Code 2026 – C#, C++ and Go

Solutions for [Advent of Code 2026](https://adventofcode.com/2026) (12 days), each puzzle solved three times –
in **C# (.NET 10; measured both as Native AOT and as a normal JIT build)**, **C++23** and **Go** – in the idiomatic style of each language, with
reproducible benchmarks rendered as Mermaid charts. A day may also include an extra performance-focused
variant (for example `day01/go-fast`); build, test, run and bench scripts pick those up automatically.

<!-- INDEX:START -->
| Day | Puzzle | Stars | Fastest in-process (parse+P1+P2) | Fastest process (mean) | Details |
|---:|---|:---:|---|---|---|
| 1 | [Dusty Shed](https://adventofcode.com/2026/day/1) | ⭐⭐ | Go (fast) – 23.3 µs | C++ – 1.09 ms | [day01](day01/README.md) |
| 2 | [Fulminating Farmland](https://adventofcode.com/2026/day/2) | ⭐⭐ | C++ – 2.8 µs | C++ – 1.02 ms | [day02](day02/README.md) |
| 3 | [Foggy Forest](https://adventofcode.com/2026/day/3) | ⭐⭐ | C# (JIT) – 5.81 ms | C# (AOT) – 9.58 ms | [day03](day03/README.md) |
| 4 | [Perilous Pier](https://adventofcode.com/2026/day/4) | ⭐⭐ | Go – 340.0 µs | C++ – 1.69 ms | [day04](day04/README.md) |
| 5 | [Rhythmic Factory](https://adventofcode.com/2026/day/5) | ⭐⭐ | C++ – 574.0 µs | C++ – 1.75 ms | [day05](day05/README.md) |
| 6 | [Obscured Airfield](https://adventofcode.com/2026/day/6) | ⭐⭐ | C++ – 261.7 µs | C++ – 1.61 ms | [day06](day06/README.md) |
| 7 | [Lava Flows](https://adventofcode.com/2026/day/7) | ⭐⭐ | C++ – 4.43 ms | C++ – 5.86 ms | [day07](day07/README.md) |
<!-- INDEX:END -->

## Leaderboard

Every day the four main implementations compete in two separate categories: **Speed** (in-process parse + part 1 +
part 2, median) and **Memory** (peak RSS of the whole process). Best 🟩 +1, worst 🟥 −1, everybody else 0; ties are
judged on the displayed value and tied winners/losers split the point. Extra optimised variants (day 1 "Go (fast)")
appear on the charts but are not scored. The table below is generated from `dayNN/bench/results.json`
by `scripts/leaderboard.py` (run by `scripts/update_index.py`).

<!-- LEADERBOARD:START -->
| # | Implementation | Speed | Memory | **Total** |
|--:|---|--:|--:|--:|
| 1 | C++ 🟩 | +3.5 | 0 | **+3.5** |
| 2 | Go 🟩 | −3.5 | +7 | **+3.5** |
| 3 | C# (AOT) | −1 | 0 | **−1** |
| 4 | C# (JIT) 🟥 | +1 | −7 | **−6** |

Per day (each cell: speed points / memory points):

| Day | C# (AOT) | C# (JIT) | C++ | Go |
|---|---:|---:|---:|---:|
| [1. Dusty Shed](day01/README.md) | 0 / 0 | 0 / −1 | +1 / 0 | −1 / +1 |
| [2. Fulminating Farmland](day02/README.md) | −1 / 0 | 0 / −1 | +1 / 0 | 0 / +1 |
| [3. Foggy Forest](day03/README.md) | 0 / 0 | +1 / −1 | −0.5 / 0 | −0.5 / +1 |
| [4. Perilous Pier](day04/README.md) | 0 / 0 | 0 / −1 | −1 / 0 | +1 / +1 |
| [5. Rhythmic Factory](day05/README.md) | 0 / 0 | 0 / −1 | +1 / 0 | −1 / +1 |
| [6. Obscured Airfield](day06/README.md) | 0 / 0 | 0 / −1 | +1 / 0 | −1 / +1 |
| [7. Lava Flows](day07/README.md) | 0 / 0 | 0 / −1 | +1 / 0 | −1 / +1 |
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
dayNN --self-test          (C# / C++) runs the puzzle examples; Go uses `go test`
```

## Quick start

```bash
export AOC_SESSION=...            # adventofcode.com session cookie (never committed)
scripts/fetch.sh 3                # puzzle page -> .private/, input -> inputs/ (both git-ignored)
scripts/build.sh 3                # C# (Native AOT and JIT), Release C++, Go
scripts/test.sh 3                 # examples in all three languages
scripts/run.sh 3                  # run all three, verify the answers agree
scripts/bench.sh 3 && python3 scripts/report.py 03 && scripts/render.sh 3
```

Requirements: .NET SDK 10 (+ `clang`, `zlib1g-dev` for Native AOT), g++ ≥ 14 (+ gcc for the memory launcher) and CMake ≥ 3.25, Go ≥ 1.24,
`hyperfine`, Python 3 with Pillow, and `@mermaid-js/mermaid-cli` for PNG rendering.

## Inputs

Following the [Advent of Code policy](https://adventofcode.com/2026/about), puzzle inputs and puzzle texts are
**not** committed (`inputs/` and `.private/` are git-ignored). Unit tests only use the short examples from the
puzzle statements.
