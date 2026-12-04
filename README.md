# Advent of Code 2026 – C#, C++ and Go

Solutions for [Advent of Code 2026](https://adventofcode.com/2026) (12 days), each puzzle solved three times –
in **C# (.NET 10; measured both as Native AOT and as a normal JIT build)**, **C++23** and **Go** – in the idiomatic style of each language, with
reproducible benchmarks rendered as Mermaid charts. A day may also include an extra performance-focused
variant (for example `day01/go-fast`); build, test, run and bench scripts pick those up automatically.

<!-- INDEX:START -->
| Day | Puzzle | Stars | Fastest in-process (parse+P1+P2) | Fastest process (mean) | Details |
|---:|---|:---:|---|---|---|
| 1 | [Dusty Shed](https://adventofcode.com/2026/day/1) | ⭐⭐ | Go (fast) – 26.4 µs | Go (fast) – 1.14 ms | [day01](day01/README.md) |
| 2 | [Fulminating Farmland](https://adventofcode.com/2026/day/2) | ⭐⭐ | C++ – 3.3 µs | C++ – 1.05 ms | [day02](day02/README.md) |
| 3 | [Foggy Forest](https://adventofcode.com/2026/day/3) | ⭐⭐ | C# (AOT) – 7.86 ms | C# (AOT) – 10.40 ms | [day03](day03/README.md) |
| 4 | [Perilous Pier](https://adventofcode.com/2026/day/4) | ⭐⭐ | Go – 335.0 µs | Go – 1.56 ms | [day04](day04/README.md) |
<!-- INDEX:END -->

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
