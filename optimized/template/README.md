# Optimized day __D__: TITLE

[Puzzle page](https://adventofcode.com/2026/day/__D__) · Baseline (idiomatic) solutions and the problem statement in
my own words: [`day__DD__`](../../day__DD__/README.md) · Rules and build flags of the optimized set:
[`optimized/README.md`](../README.md)

## Where the baseline spends its time

Per phase, per language, from `day__DD__/bench/results.json` (in-process medians): what dominates and why
(algorithm, allocation, parsing, boxing, interpreter overhead, ...).

## Optimizations

The ideas shared by all languages, each with the measured effect (µs before → after, which phase).

1. …
2. …

### Per language

| Variant | Parse | Part 1 | Part 2 | Notes |
|---|---|---|---|---|
| C++ | | | | |
| Rust | | | | |
| C# (AOT / JIT) | | | | |
| Go | | | | |
| Python | | | | |
| Haskell | | | | |

### What did not work

Ideas that were tried and measured but did not help (and why), so they are not retried.

## Correctness

All seven variants print the same answers as the baseline (`scripts/run.sh -O __D__` → `AGREE`); the puzzle
examples are kept as tests, plus: … (brute-force / randomised comparisons for the shortcuts above).

Speed-up summary (generated table below): … The charts draw each language's baseline result as a translucent ghost
bar behind the solid optimized bar.

<!-- BENCH:START -->
<!-- BENCH:END -->
