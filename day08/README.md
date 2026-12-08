# Day 8: Word Pass

[Puzzle page](https://adventofcode.com/2026/day/8) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

The input is three lines: a short **seed** word (14 lowercase letters in my input), a **password start** position
and a **password length** (16 in my input). The seed is grown into a much longer string step by step:

* on step `N` (N = 1, 2, 3, …) take the `N` letters that begin at position `N` (positions are counted from 1), i.e.
  positions `N … 2N−1`, and append them **in reverse order** to the end of the string.

So step 1 appends a copy of letter 1, step 2 appends letters 3, 2, step 3 appends letters 5, 4, 3, and so on. After
`k` steps the string has grown by `1 + 2 + … + k = k(k+1)/2` letters. The password is the `length` letters starting
at position `start` of the grown string.

A tiny example (from the statement) with seed `abcde`:

```
seed     abcde
step 1   abcde + a          (copy of position 1)
step 2   abcdea + cb        (positions 2..3 = "bc", reversed)
step 3   abcdeacb + edc     (positions 3..5 = "cde", reversed)
step 4   abcdeacbedc + caed (positions 4..7 = "deac", reversed)
...
```

After 11 steps the string is 71 letters long, and the 8 letters starting at position 60 are `dceacbed`.

* **Part 1** – read the password at the given start position (≈ 1 500 in my input, about 55 steps of growth).
* **Part 2** – the same, but the start position is moved **10¹⁴ letters further**. For the example the 8 letters at
  position 100 000 000 000 060 are `edebcaac`. Building a string of 10¹⁴ letters (100 TB) is impossible, so part 2
  needs a way to find a letter without building the string.

## Approach

### Key observation: every appended letter is a copy of an earlier letter

Let `L` be the seed length and `T(k) = k(k+1)/2`. Step `k` writes its `k` letters at positions
`L + T(k−1) + 1 … L + T(k)`, and the letter at offset `j` (0-based) of that block is a copy of position `2k − 1 − j`
(the source range `k … 2k−1` read backwards). That position is much smaller than the original one (about
`√(8·p)` instead of `p`), so we can **follow the copies back** until we land inside the seed:

1. **Parse** the three `Key: value` lines.
2. For each password position `p` (from `start` to `start + length − 1`):
   1. while `p > L`: let `n = p − L` (which appended letter it is, counted from 1);
   2. find the step `k` that wrote it – the smallest `k` with `T(k) ≥ n` (estimate `k ≈ √(2n)` with a floating-point
      square root, then correct it by ±1 with exact integer comparisons);
   3. `j = n − T(k−1) − 1` is the offset inside that step's block; continue with `p = 2k − 1 − j`;
   4. once `p ≤ L` the letter is `seed[p]`.
3. **Part 1** = those letters for the given start; **Part 2** = the same with `start + 10¹⁴`.

Part 1 could be solved by simply building the string (≈ 1 500 letters), but using the same lookup for both parts
keeps all languages on one algorithm; the brute-force string builder is kept only for the tests, which check that
the lookup reproduces the explicitly built string letter by letter.

### Why it works

The string is never modified, only extended, and the source range of step `k` (`k … 2k−1`) always lies inside the
string that existed before step `k` (it already has `L + T(k−1) ≥ 2k − 1` letters for any seed of length ≥ 2).
So the letter at an appended position is *equal* to the letter at its source position, and the source is strictly
smaller (`2k − 1 < L + T(k−1) + 1`). A strictly decreasing sequence of positive positions ends inside the seed, where
the letter is known. The step `k` is unique because the blocks of consecutive steps tile the positions after the
seed without gaps or overlaps.

### Complexity and why it is fast enough

One lookup step maps a position `p` to roughly `√(8p)`: for `p ≈ 10¹⁴` that is
`10¹⁴ → 2.7·10⁷ → 1.2·10⁴ → 260 → …`, so the number of steps grows like `log log p` – 3–4 hops per letter in part 1
and 5–6 in part 2 on my input. Each hop is one square root plus a couple of multiplications. With `m` password
letters the whole solution is `O(m · log log p)` time and `O(m)` memory – well under a microsecond per part in the
compiled languages. All numbers fit in 64-bit integers (`T(k)` for `k ≈ 1.4·10⁷` is ≈ 10¹⁴), and `√(2n)` in a
`double` is accurate to far better than ±1 at this size; the correction loops make the result exact anyway.

### Algorithm

```mermaid
flowchart LR
    IN(["input file"]) --> PARSE["<b>Parse</b><br/>seed (length L),<br/>start, length"]
    PARSE --> P1["Part 1:<br/>positions start …<br/>start+length−1"]
    PARSE --> P2["Part 2:<br/>positions start+10¹⁴ …"]
    P1 --> LA
    P2 --> LA

    subgraph LOOKUP ["letterAt(p): follow the copies back"]
        direction TB
        LA{"p ≤ L ?"}
        LA -- no --> LB["n = p − L<br/>(n-th appended letter)"]
        LB --> LC["k = smallest step with<br/>k(k+1)/2 ≥ n<br/>(√(2n), then ±1 fix)"]
        LC --> LD["j = n − T(k−1) − 1<br/>(offset in step k's block)"]
        LD --> LE["p = 2k − 1 − j<br/>(source, read backwards)"]
        LE --> LA
        LA -- yes --> LF(["letter = seed[p]"])
    end

    LF --> OUT(["join letters → password"])
```

### Worked example

Seed `abcde` (`L = 5`), part 2, first letter at `p = 100 000 000 000 060`:

| hop | p | n = p − 5 | step k | offset j | source 2k−1−j |
|--:|--:|--:|--:|--:|--:|
| 1 | 100 000 000 000 060 | 100 000 000 000 055 | 14 142 136 | 1 749 874 | 26 534 397 |
| 2 | 26 534 397 | 26 534 392 | 7 285 | 2 421 | 12 148 |
| 3 | 12 148 | 12 143 | 156 | 52 | 259 |
| 4 | 259 | 254 | 23 | 0 | 45 |
| 5 | 45 | 40 | 9 | 3 | 14 |
| 6 | 14 | 9 | 4 | 2 | 5 |
| – | 5 | inside the seed | | | **`e`** |

Check of the last hop against the explicit string: step 4 appends positions 7, 6, 5, 4 at positions 12–15, so
position 14 (offset 2) is a copy of position 5 = `e`. And `e` is indeed the first letter of the expected `edebcaac`.

## Implementation notes per language

| | C# (.NET 10) – AOT and JIT | C++23 | Go |
|---|---|---|---|
| Parse | `Split` into lines, LINQ `Select` + `ToDictionary` over `Split(':', 2)`, `sealed record Input(Seed, Start, Length)` | `std::views::split` over a `string_view`, `find(':')` + trim, `std::from_chars`; aggregate `struct Input` with defaulted `operator==` | `strings.Lines` + `strings.Cut`, `switch` on the key, `strconv.ParseInt` |
| Lookup | `while` loop, `Math.Sqrt` estimate + correction loops, `long` arithmetic | same loop, `std::sqrt`, `constexpr triangle` | same loop, `math.Sqrt` |
| Password | `string.Create` filling the span in place | `views::iota \| views::transform \| ranges::to<std::string>` | `strings.Builder` with `Grow` |
| Part 2 | `const long Part2Offset = 100_000_000_000_000` | `inline constexpr std::int64_t part2Offset = 100'000'000'000'000` | `const Part2Offset int64 = 100_000_000_000_000` |
| Tests | `--self-test`: parse, strings after 4 and 11 steps, part 1 and part 2 examples, lookup = brute force for 200 steps | `--self-test`: same checks | `go test`: same checks, brute force for 3 seeds × 300 steps |

C# (AOT) vs C# (JIT): same sources; AOT is a self-contained Native AOT executable, JIT is the ordinary
framework-dependent Release build. In process they are almost equal (1.64 µs vs 1.76 µs) – the work is a few dozen
integer operations and a `sqrt` per letter, which both compilers turn into the same tight loop; after the warm-up
the JIT has nothing left to optimise with dynamic PGO. As a process the difference is all start-up: ≈ 1.6 ms for
AOT versus ≈ 27 ms for the JIT build (loading the runtime and JIT-compiling `Main`, LINQ and the dictionary code),
and 3.9 MB versus 26.5 MB peak memory.

| | Rust | Python | Haskell |
|---|---|---|---|
| Parse | `impl FromStr for Input` with `split_once(':')`, `match` on the key, `?` error propagation | `str.partition(":")` in a generator → `dict`, frozen `@dataclass Input` | `break (== ':')` in a list comprehension → `Data.Map.Strict`; seed stored as a 1-based `Data.Array` for O(1) indexing; `NFData` derived via `Generic` |
| Lookup | `while` loop on `u64`, `f64::sqrt` estimate | same loop with exact `math.isqrt` (Python ints are arbitrary precision) | tail-recursive `go`, `floor . sqrt` estimate, guards |
| Password | `(start..start+len).map(…).collect::<String>()` | `"".join(generator)` | `map (letterAt inp) [from .. from+count−1]` |
| Tests | `cargo test` (brute-force builder behind `#[cfg(test)]`) | `unittest` (`test_solution.py`) | `--self-test` in the binary |

Both answers are **text**, so `Part1`/`Part2` return strings in all languages; as on day 7, the only harness change
is that the C#, C++ and Go benchmark loops fold the string *length* into the anti-optimisation sink.

Differences between the languages: the algorithm and the arithmetic are identical, and the work is so small (16 letters
× 3–6 hops) that the in-process numbers are dominated by constant costs. C++ is fastest in every component (no
allocations except the 16-byte result string, trivial `from_chars` parsing). C#, Go and Rust are within ≈ 40 % of it;
Rust's part 1/2 are a little slower, most likely because `collect::<String>()` pushes UTF-8 `char`s one by one with capacity
checks. Haskell's parse (3.2 µs) is the slowest of the compiled languages because the input is a lazy `String`
(a linked list of characters) that is split, trimmed and put into a `Map`; its lookups are fast. Python is ≈ 30–45×
slower than the compiled languages in the parts: every hop is a handful of interpreted bytecodes on boxed integers
(the arithmetic itself is trivial). As whole processes, Rust starts fastest (0.6 ms) and is the leanest (2.0 MB);
C# (JIT) and Python pay for starting their runtimes (≈ 26–27 ms).

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All seven implementations (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell) produce identical answers on the real
input (answers are not published because the input is private).

**Benchmark summary** (details, charts and points below).

* In-process total (parse + part 1 + part 2): **C++ 1.19 µs**, Go 1.35 µs, C# (AOT) 1.64 µs, Rust 1.67 µs,
  C# (JIT) 1.76 µs, Haskell 5.07 µs, **Python 52.8 µs**. Part 2 takes about twice as long as part 1 because its
  positions need 5–6 hops instead of 3–4.
* Whole process: Rust 0.63 ms, C++ 1.06 ms, Go 1.15 ms, Haskell 1.27 ms, C# (AOT) 1.64 ms, Python 26.4 ms,
  **C# (JIT) 26.6 ms** – the computation is negligible, so this is pure start-up cost.
* Peak memory: Rust 2.0 MB, Go 2.1 MB, C++ 3.7 MB, C# (AOT) 3.9 MB, Haskell 4.0 MB, Python 12.2 MB, **C# (JIT) 26.5 MB**.
* Points: speed – C++ +1 (best part 1, part 2 and total), Python −1; memory – Rust +1, C# (JIT) −1.

Points (generated below): Speed is weighted – part 1 best +0.25 / worst −0.25, part 2 best +0.25 / worst −0.25,
total parse + part 1 + part 2 best +0.5 / worst −0.5; Memory (peak RSS) best +1 / worst −1; ties on the displayed
value share the points.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-08T06:30:43+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.18.66+.
Toolchains: .NET 10.0.404, g++ (Debian 14.2.0-19) 14.2.0, go version go1.27.3 linux/amd64, rustc 1.100.1 (20ddd0171 2026-11-25), Python 3.13.5 (CPython), GHC 9.10.3.
C# is measured in two modes built from the same sources: **C# (AOT)** is a self-contained Native AOT executable
(`PublishAot`), **C# (JIT)** is the ordinary framework-dependent Release build executed by the .NET runtime
(tiered JIT, dynamic PGO and other defaults, no ReadyToRun).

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
| C# (AOT) | 0.429 | 0.403 | 0.810 | 1.64 | 1.64 ± 0.30 | 1.18 | 3.9 |
| C# (JIT) | 0.336 | 0.474 | 0.954 | 1.76 | 26.62 ± 3.16 | 22.90 | 26.5 |
| C++ | 0.088 | 0.360 | 0.746 | 1.19 | 1.06 ± 0.19 | 0.73 | 3.7 |
| Go | 0.131 | 0.417 | 0.802 | 1.35 | 1.15 ± 0.23 | 0.75 | 2.1 |
| Rust | 0.131 | 0.509 | 1.03 | 1.67 | 0.63 ± 0.15 | 0.37 | 2.0 |
| Python | 1.83 | 16.52 | 34.49 | 52.84 | 26.39 ± 2.90 | 22.24 | 12.2 |
| Haskell | 3.20 | 0.695 | 1.18 | 5.07 | 1.27 ± 0.27 | 0.79 | 4.0 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the seven scored
implementations); everything else is blue. Lower is better everywhere.

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1050
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 8: speed (scored), parse+P1+P2 median (µs)"
    x-axis ["C# (AOT) 1.64", "C# (JIT) 1.76", "C++ 1.19", "Go 1.35", "Rust 1.67", "Python 52.8", "Haskell 5.07"]
    y-axis "time, µs" 0 --> 70
    bar [1.64, 1.76, -70, 1.35, 1.67, -70, 5.07]
    bar [-70, -70, 1.19, -70, -70, -70, -70]
    bar [-70, -70, -70, -70, -70, 52.8, -70]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1050
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 8: parse, in-process median (µs)"
    x-axis ["C# (AOT) 0.43", "C# (JIT) 0.34", "C++ 0.088", "Go 0.13", "Rust 0.13", "Python 1.83", "Haskell 3.2"]
    y-axis "time, µs" 0 --> 4
    bar [0.43, 0.34, -4, 0.13, 0.13, 1.83, -4]
    bar [-4, -4, 0.088, -4, -4, -4, -4]
    bar [-4, -4, -4, -4, -4, -4, 3.2]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1050
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 8: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 0.4", "C# (JIT) 0.47", "C++ 0.36", "Go 0.42", "Rust 0.51", "Python 16.5", "Haskell 0.69"]
    y-axis "time, µs" 0 --> 20
    bar [0.4, 0.47, -20, 0.42, 0.51, -20, 0.69]
    bar [-20, -20, 0.36, -20, -20, -20, -20]
    bar [-20, -20, -20, -20, -20, 16.5, -20]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1050
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 8: part 2, in-process median (µs)"
    x-axis ["C# (AOT) 0.81", "C# (JIT) 0.95", "C++ 0.75", "Go 0.8", "Rust 1.03", "Python 34.5", "Haskell 1.18"]
    y-axis "time, µs" 0 --> 40
    bar [0.81, 0.95, -40, 0.8, 1.03, -40, 1.18]
    bar [-40, -40, 0.75, -40, -40, -40, -40]
    bar [-40, -40, -40, -40, -40, 34.5, -40]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1050
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 8: whole process, mean (ms)"
    x-axis ["C# (AOT) 1.64", "C# (JIT) 26.6", "C++ 1.06", "Go 1.15", "Rust 0.63", "Python 26.4", "Haskell 1.27"]
    y-axis "time, ms" 0 --> 40
    bar [1.64, -40, 1.06, 1.15, -40, 26.4, 1.27]
    bar [-40, -40, -40, -40, 0.63, -40, -40]
    bar [-40, 26.6, -40, -40, -40, -40, -40]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 1050
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 8: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.9", "C# (JIT) 26.5", "C++ 3.7", "Go 2.1", "Rust 2", "Python 12.2", "Haskell 4"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [3.9, -40, 3.7, 2.1, -40, 12.2, 4.0]
    bar [-40, -40, -40, -40, 2.0, -40, -40]
    bar [-40, 26.5, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 1.64 | 0 | 0 | 0 | **0** | 3.9 | **0** | **0** |
| C# (JIT) | 1.76 | 0 | 0 | 0 | **0** | 26.5 | **−1** | **−1** |
| C++ | 1.19 | +0.25 | +0.25 | +0.5 | **+1** | 3.7 | **0** | **+1** |
| Go | 1.35 | 0 | 0 | 0 | **0** | 2.1 | **0** | **0** |
| Rust | 1.67 | 0 | 0 | 0 | **0** | 2.0 | **+1** | **+1** |
| Python | 52.84 | −0.25 | −0.25 | −0.5 | **−1** | 12.2 | **0** | **−1** |
| Haskell | 5.07 | 0 | 0 | 0 | **0** | 4.0 | **0** | **0** |

<!-- BENCH:END -->
