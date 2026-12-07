# Day __D__: TITLE

[Puzzle page](https://adventofcode.com/2026/day/__D__) · Status: STATUS

## Problem (in my own words)

Plain-words description for someone who has not read the puzzle, with a tiny concrete example.

* **Part 1** – …
* **Part 2** – …

## Approach

Idea step by step, why it is correct, complexity, why it is fast enough.

### Algorithm

```mermaid
flowchart LR
    IN(["input file"]) --> PARSE["Parse"]
    PARSE --> P1["Part 1"]
    PARSE --> P2["Part 2"]
```

### Worked example

A small example followed by hand through the algorithm.

## Implementation notes per language

| | C# (.NET 10) – AOT and JIT | C++23 | Go |
|---|---|---|---|
| Parse | | | |
| Part 1 | | | |
| Part 2 | | | |
| Tests | `--self-test` in the C# binary | `--self-test` in the binary | `go test` |

C# (AOT) vs C# (JIT): same sources; AOT is a self-contained Native AOT executable, JIT is the ordinary
framework-dependent Release build. Differences: …

| | Rust | Python | Haskell |
|---|---|---|---|
| Parse | | | |
| Part 1 | | | |
| Part 2 | | | |
| Tests | `cargo test` | `unittest` (`test_solution.py`) | `--self-test` in the binary |

Differences between the languages (data structures, what is idiomatic, what costs time or memory): …

## Results

| Part | Result |
|---|---|
| 1 | |
| 2 | |

All implementations (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell) produce identical answers on the real input
(answers are not published because the input is private).

Benchmark summary: who is fastest / leanest and why. Points (generated below): Speed is weighted – part 1 best +0.25 /
worst −0.25, part 2 best +0.25 / worst −0.25, total parse + part 1 + part 2 best +0.5 / worst −0.5; Memory (peak RSS)
best +1 / worst −1; ties on the displayed value share the points.

<!-- BENCH:START -->
<!-- BENCH:END -->
