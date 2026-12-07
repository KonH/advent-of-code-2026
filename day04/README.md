# Day 4: Perilous Pier

[Puzzle page](https://adventofcode.com/2026/day/4) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

Every shipping container has a barcode: a string of colors, each one of `r o y g b v` (red, orange, yellow, green,
blue, violet). The barcodes are damaged, so some positions are unreadable and shown as `?` - such a position could
have been any color.

All barcodes must be printed again on a printer that is billed **per instruction**, not per barcode length. You give
the printer a short *program* - a sequence of colors - and it repeats that program over and over until the barcode
is long enough (the last repetition is simply cut off). A program is acceptable if the printed barcode agrees with
every *readable* position of the damaged one; `?` positions can come out as any color. The goal is the shortest
acceptable program.

A tiny example:

```
damaged barcode   ?rv
program "vr"      v r | v r ...      -> printed "vrv"   (pos 0 is "?", so anything goes; pos 1 = r, pos 2 = v)
program "v"       v v v              -> pos 1 should be r, got v   -> not acceptable
program "r"       r r r              -> pos 2 should be v, got r   -> not acceptable
```

so the answer for `?rv` is 2. A barcode that is all `?` needs 1 instruction (any single color).

* **Part 1** – the input has 4 010 lines, each a short barcode (2 to 8 characters). Find the shortest program
  for every line and add the lengths together.
* **Part 2** – the line breaks turn out to be accidental: the whole file is **one** barcode of 20 000 characters
  (about two thirds of it unreadable). Find the shortest program for that single barcode.

## Approach

Think of a program of length `p` as `p` *slots*. Position `i` of the printed barcode always comes from slot
`i mod p`, so slot `r` is responsible for positions `r, r+p, r+2p, …` (its *class*). The program works exactly
when, inside each class, all **readable** colors are equal: then the slot is set to that color, and a class made of
`?` only can take any color. So:

> a program of length `p` exists  ⇔  in every class `{r, r+p, r+2p, …}` there are no two different readable colors.

I call this check `Fits(code, p)`. The shortest program is the smallest `p` for which `Fits` is true, found by trying
`p = 1, 2, 3, …`. This always terminates: with `p = length` every class holds one position, so it always fits (a
barcode of only `?` still costs one instruction, hence `max(length, 1)`). Both parts use the same function,
`MinPeriod`: part 1 sums it over the lines, part 2 calls it once on all lines glued together.

### Algorithm

```mermaid
flowchart LR
    IN(["input file"]) --> PARSE["<b>Parse</b><br/>split on newlines, trim,<br/>drop empty lines<br/>→ list of barcodes"]

    PARSE --> P1A["<b>Part 1</b><br/>total = 0"]
    P1A --> P1B{"another<br/>barcode?"}
    P1B -- yes --> P1C["p = MinPeriod(barcode)<br/>total += p"]
    P1C --> P1B
    P1B -- no --> P1R(["Part 1 answer = total"])

    PARSE --> P2A["<b>Part 2</b><br/>glue all lines into one<br/>barcode (20 000 chars)"]
    P2A --> P2B["p = MinPeriod(glued barcode)"]
    P2B --> P2R(["Part 2 answer = p"])

    P1C -.-> MIN
    P2B -.-> MIN

    subgraph MIN ["MinPeriod(code): smallest program length"]
        direction TB
        M1["p = 1"] --> M2{"p &lt; length?"}
        M2 -- no --> M3(["return max(length, 1)"])
        M2 -- yes --> M4{"Fits(code, p)?"}
        M4 -- yes --> M5(["return p"])
        M4 -- no --> M6["p = p + 1"]
        M6 --> M2
    end

    MIN -.-> FIT

    subgraph FIT ["Fits(code, p): does a program of length p exist?"]
        direction TB
        F1["slot r = 0"] --> F2{"r &lt; p?"}
        F2 -- no --> F9(["fits"])
        F2 -- yes --> F3["seen = none<br/>i = r"]
        F3 --> F4{"i &lt; length?"}
        F4 -- no --> F8["r = r + 1"]
        F8 --> F2
        F4 -- yes --> F5{"code[i] is ?"}
        F5 -- yes --> F7["i = i + p"]
        F5 -- no --> F6{"seen is none or<br/>equals code[i]?"}
        F6 -- yes --> F6B["seen = code[i]"] --> F7
        F6 -- no --> F10(["conflict:<br/>does not fit"])
        F7 --> F4
    end
```

### Worked example

Barcode `o??v???y` (length 8; expected answer 5). For each `p`, the classes and the first conflict:

| p | classes (positions → readable colors) | verdict |
|--:|---|---|
| 1 | `0..7` → o, v, y | `o` vs `v` conflict |
| 2 | `0,2,4,6` → o · `1,3,5,7` → v, y | `v` vs `y` conflict |
| 3 | `0,3,6` → o, v · … | `o` vs `v` conflict |
| 4 | `0,4` → o · `1,5` → – · `2,6` → – · `3,7` → v, y | `v` vs `y` conflict |
| 5 | `0,5` → o · `1,6` → – · `2,7` → y · `3` → v · `4` → – | **fits** → answer 5 |

For `p = 5` the slots are `o`, free, `y`, `v`, free; filling the free ones with `r` gives the program `oryvr`, which
prints `oryvrory` and matches every readable position of `o??v???y`.

### Why it is correct

* *Necessary*: if a program of length `p` matches the barcode, two readable positions in the same class were
  printed by the same slot, so they carry the same color - no conflict can exist.
* *Sufficient*: if no class has a conflict, give every slot the one color its class contains (or any color if the
  class is all `?`); every readable position then matches.
* *Minimal*: `p` is tried in increasing order, so the first one that fits is the shortest. Note that fitting is not
  monotonic (`p = 4` can fail while `p = 5` fits), which is why every `p` is tried rather than binary-searched.
* A class lookup is cheap: stepping `i += p` visits only that class.

### Complexity and why part 2 is fast

A single `Fits` costs at most `O(length)` - every position is looked at once - and `MinPeriod` may call it up to
`length` times, so the worst case is `O(length · answer)`. For part 1 that is irrelevant (barcodes have at most 8
characters). Part 2 looks scary - 20 000 characters and an answer in the thousands would be tens of millions of
steps if every `Fits` had to scan everything - but `Fits` **stops at the first conflict**, and with six colors a
wrong `p` collides almost immediately: on my input the entire search for part 2 inspects only about 34 000
characters in total (≈ 1.7 per input character), which takes about 150 µs. Only the final, successful `p` scans the
whole barcode. (An FFT-based "which distances conflict" approach would have a better worst case, but is unnecessary
at this size.)

The Go tests also cross-check `MinPeriod` against an independent "print and compare" brute force on 2 000 random
barcodes built from a planted period plus noise.

## Implementation notes per language

| | C# (.NET 10) – AOT and JIT | C++23 | Go |
|---|---|---|---|
| Parse | `string.Split` with `RemoveEmptyEntries \| TrimEntries` → `string[]` | `std::views::split('\n')` → `std::vector<std::string>` (short strings stay in SSO buffers) | `strings.Fields` → `[]string` |
| Period test | `Fits(ReadOnlySpan<char>, int)` with nested `for` loops | `fits(std::string_view, size_t)` | `Fits(string, int)` with a `switch` on the three cases |
| Part 1 | LINQ `input.Sum(code => (long)MinPeriod(code))` | `std::transform_reduce` | plain `for … range` loop |
| Part 2 | `MinPeriod(string.Concat(input))` | `input \| std::views::join \| std::ranges::to<std::string>()` | `MinPeriod(strings.Join(in, ""))` |
| Tests | `--self-test`: per-barcode example lengths, part 1 and part 2 examples | `--self-test`: same examples | `go test`: same examples + random cross-check vs. brute force |

**C# (AOT) vs C# (JIT)** use exactly the same sources. AOT is the self-contained Native AOT executable (machine code
produced at build time, no JIT and no runtime to load). JIT is the ordinary framework-dependent Release build: the
`dotnet` host loads the runtime, then every method is compiled when first called and later recompiled by the tiered
JIT with profile guidance. The algorithm and loop structure are identical in all variants, so in-process timings are
close; the real differences are start-up and memory.

### Rust, Python and Haskell

**Rust, Python and Haskell** implement exactly the same algorithm. Rust is written with iterators, `enum`/`match` and
the standard collections, without `unsafe` or external crates; Python is plain, readable standard-library code (no
NumPy); Haskell is pure functional code with strict containers, and its benchmark harness forces every result with
`Control.DeepSeq.force` so laziness cannot skip work.

| | Rust | Python | Haskell |
|---|---|---|---|
| Data | `Vec<String>`; `fits` works on `&[u8]` | `list[str]` | `[String]`, converted to an unboxed `UArray Int Char` per barcode |
| Residue-class check | `iter().step_by(period)` + `filter(!= '?')` + `Option::get_or_insert` as the "first readable colour" | slicing `code[r::period]` and a `seen` variable | list comprehension over `[r, r+p ..]`, `all (== c)` |
| Smallest period | `(1..len).find(…)` | `next(generator, default)` | `filter` + pattern match on the first element (lazy, stops at the first fit) |
| Tests | `cargo test` | `unittest` | `--self-test` |

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All seven implementations (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell) produce identical answers on the real input (answers are not
published because the input is private).

**Benchmark summary** (details, charts and points below).

* In-process total (parse + part 1 + part 2): Go 406 µs, Rust 425 µs, C# (JIT) 429 µs, C# (AOT) 464 µs, C++ 493 µs,
  Haskell 2.7 ms, **Python 4.4 ms**. The compiled languages are within 20 % of each other: Go's `strings.Fields`
  returns substrings without copying; Rust has the fastest part 1 (`step_by` over a byte slice), C# (JIT) the fastest
  part 2. Python's part 1 is a pure interpreter loop over characters (3.1 ms).
* Whole process: Rust 1.4 ms, Go 1.8 ms, C++ 1.9 ms, C# (AOT) 2.6 ms, Haskell 7.0 ms, Python 16 ms, **C# (JIT) 33 ms**.
* Peak memory: Go 2.2 MB, Rust 2.3 MB, C++ 3.8 MB, C# (AOT) 3.9 MB, Python 8.8 MB, Haskell 9.2 MB, **C# (JIT) 27.6 MB**.
* Points: speed – Rust +0.25 (part 1), C# (JIT) +0.25 (part 2), Go +0.5 (total), Python −1; memory – Go +1, C# (JIT) −1.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-07T08:02:11+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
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
| C# (AOT) | 93.91 | 187.6 | 182.7 | 464.2 | 2.57 ± 1.81 | 1.92 | 3.9 |
| C# (JIT) | 88.42 | 186.3 | 154.0 | 428.7 | 32.99 ± 3.81 | 28.87 | 27.6 |
| C++ | 102.3 | 163.3 | 227.6 | 493.2 | 1.87 ± 0.49 | 1.38 | 3.8 |
| Go | 76.95 | 148.9 | 180.3 | 406.2 | 1.84 ± 0.22 | 1.41 | 2.2 |
| Rust | 117.1 | 144.4 | 163.4 | 425.0 | 1.36 ± 0.20 | 1.05 | 2.3 |
| Python | 105.8 | 3061.4 | 1246.6 | 4413.8 | 16.04 ± 2.04 | 13.59 | 8.8 |
| Haskell | 837.4 | 1035.8 | 814.4 | 2687.6 | 6.99 ± 1.25 | 5.16 | 9.2 |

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
    title "Day 4: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 0.46", "C# (JIT) 0.43", "C++ 0.49", "Go 0.41", "Rust 0.42", "Python 4.41", "Haskell 2.69"]
    y-axis "time, ms" 0 --> 6
    bar [0.46, 0.43, 0.49, -6, 0.42, -6, 2.69]
    bar [-6, -6, -6, 0.41, -6, -6, -6]
    bar [-6, -6, -6, -6, -6, 4.41, -6]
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
    title "Day 4: parse, in-process median (µs)"
    x-axis ["C# (AOT) 93.9", "C# (JIT) 88.4", "C++ 102.3", "Go 77", "Rust 117.1", "Python 105.8", "Haskell 837.4"]
    y-axis "time, µs" 0 --> 1000
    bar [93.9, 88.4, 102.3, -1000, 117.1, 105.8, -1000]
    bar [-1000, -1000, -1000, 77.0, -1000, -1000, -1000]
    bar [-1000, -1000, -1000, -1000, -1000, -1000, 837.4]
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
    title "Day 4: part 1, in-process median (ms)"
    x-axis ["C# (AOT) 0.19", "C# (JIT) 0.19", "C++ 0.16", "Go 0.15", "Rust 0.14", "Python 3.06", "Haskell 1.04"]
    y-axis "time, ms" 0 --> 4
    bar [0.19, 0.19, 0.16, 0.15, -4, -4, 1.04]
    bar [-4, -4, -4, -4, 0.14, -4, -4]
    bar [-4, -4, -4, -4, -4, 3.06, -4]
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
    title "Day 4: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 0.18", "C# (JIT) 0.15", "C++ 0.23", "Go 0.18", "Rust 0.16", "Python 1.25", "Haskell 0.81"]
    y-axis "time, ms" 0 --> 2
    bar [0.18, -2, 0.23, 0.18, 0.16, -2, 0.81]
    bar [-2, 0.15, -2, -2, -2, -2, -2]
    bar [-2, -2, -2, -2, -2, 1.25, -2]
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
    title "Day 4: whole process, mean (ms)"
    x-axis ["C# (AOT) 2.57", "C# (JIT) 33", "C++ 1.87", "Go 1.84", "Rust 1.36", "Python 16", "Haskell 6.99"]
    y-axis "time, ms" 0 --> 40
    bar [2.57, -40, 1.87, 1.84, -40, 16.0, 6.99]
    bar [-40, -40, -40, -40, 1.36, -40, -40]
    bar [-40, 33.0, -40, -40, -40, -40, -40]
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
    title "Day 4: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.9", "C# (JIT) 27.6", "C++ 3.8", "Go 2.2", "Rust 2.3", "Python 8.8", "Haskell 9.2"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [3.9, -40, 3.8, -40, 2.3, 8.8, 9.2]
    bar [-40, -40, -40, 2.2, -40, -40, -40]
    bar [-40, 27.6, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 464.2 | 0 | 0 | 0 | **0** | 3.9 | **0** | **0** |
| C# (JIT) | 428.7 | 0 | +0.25 | 0 | **+0.25** | 27.6 | **−1** | **−0.75** |
| C++ | 493.2 | 0 | 0 | 0 | **0** | 3.8 | **0** | **0** |
| Go | 406.2 | 0 | 0 | +0.5 | **+0.5** | 2.2 | **+1** | **+1.5** |
| Rust | 425.0 | +0.25 | 0 | 0 | **+0.25** | 2.3 | **0** | **+0.25** |
| Python | 4413.8 | −0.25 | −0.25 | −0.5 | **−1** | 8.8 | **0** | **−1** |
| Haskell | 2687.6 | 0 | 0 | 0 | **0** | 9.2 | **0** | **0** |

<!-- BENCH:END -->
