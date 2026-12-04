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

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All four implementations (C# AOT, C# JIT, C++, Go) produce identical answers on the real input (answers are not
published because the input is private).

**Benchmark summary** (details and charts below).

* In-process (parse + part 1 + part 2): Go 335 µs, C# (AOT) 391 µs, C++ 431 µs, C# (JIT) 462 µs. Go is fastest because
  `strings.Fields` returns substrings of the input buffer (no copying) while C# and C++ allocate a string per line.
  Once warmed up, the JIT-compiled C# is within ~20 % of everything else; it is slowest in part 2 (202 µs vs 155 µs
  for AOT), which I did not dig into further.
* Whole process: Go 1.56 ms, C++ 1.63 ms, C# (AOT) 2.17 ms, **C# (JIT) 25.7 ms** - for a sub-millisecond workload
  the JIT build spends over 99 % of its time starting the runtime and compiling methods.
* Peak memory of the whole process: Go 2.2 MB, C++ 3.9 MB, C# (AOT) 3.9 MB, **C# (JIT) 27.6 MB** (runtime, JIT
  and its metadata are resident).

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-04T08:24:10+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
Toolchains: .NET 10.0.404, g++ (Debian 14.2.0-19) 14.2.0, go version go1.27.3 linux/amd64.
C# is measured in two modes built from the same sources: **C# (AOT)** is a self-contained Native AOT executable
(`PublishAot`), **C# (JIT)** is the ordinary framework-dependent Release build executed by the .NET runtime
(tiered JIT, dynamic PGO and other defaults, no ReadyToRun).

* **In-process**: the input file is read once, then parse / part 1 / part 2 are each timed separately
  over 1000 iterations with the language's monotonic clock; the **median** is reported.
  For C# (JIT) this is the warmed-up steady state (the tiered JIT has long since optimised the hot loops);
  the cost of JIT warm-up shows up only in the whole-process numbers.
* **Process**: `hyperfine 1.19.0` with `-N --warmup 5 --min-runs 30`, i.e. full program run
  (process start-up, runtime init, file read, parse, both parts, output).
* **Peak memory**: maximum resident set size (RSS) of the whole process, the median of the runs recorded in
  `results.json` (`scripts/peakmem.py`; each run is a fresh process on the real input, measured with
  `wait4`/`ru_maxrss`). It includes runtime, code pages, stacks and heap, so the managed runtime dominates for tiny inputs.

| Implementation | Parse, µs | Part 1, µs | Part 2, µs | Parse+P1+P2, µs | Process mean ± σ, ms | Process min, ms | Peak RSS, MB |
|---|---:|---:|---:|---:|---:|---:|---:|
| C# (AOT) | 80.66 | 155.7 | 154.8 | 391.2 | 2.17 ± 0.23 | 1.67 | 3.9 |
| C# (JIT) | 82.97 | 175.5 | 202.0 | 460.5 | 25.72 ± 0.97 | 23.91 | 27.6 |
| C++ | 89.37 | 142.5 | 199.2 | 431.1 | 1.63 ± 0.23 | 1.31 | 3.9 |
| Go | 61.74 | 124.4 | 148.9 | 335.0 | 1.56 ± 0.20 | 1.16 | 2.2 |

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 640
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 4: parse, in-process median (µs, lower is better)"
    x-axis ["C# (AOT)", "C# (JIT)", "C++", "Go"]
    y-axis "time, µs" 0 --> 200
    bar [80.7, 83.0, 89.4, 61.7]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 640
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 4: part 1, in-process median (µs, lower is better)"
    x-axis ["C# (AOT)", "C# (JIT)", "C++", "Go"]
    y-axis "time, µs" 0 --> 300
    bar [155.7, 175.5, 142.5, 124.4]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 640
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 4: part 2, in-process median (µs, lower is better)"
    x-axis ["C# (AOT)", "C# (JIT)", "C++", "Go"]
    y-axis "time, µs" 0 --> 300
    bar [154.8, 202.0, 199.2, 148.9]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 640
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 4: whole process, hyperfine mean (ms, lower is better)"
    x-axis ["C# (AOT)", "C# (JIT)", "C++", "Go"]
    y-axis "time, ms" 0 --> 30
    bar [2.17, 25.7, 1.63, 1.56]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 640
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 4: peak memory of the whole process (MB, lower is better)"
    x-axis ["C# (AOT)", "C# (JIT)", "C++", "Go"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [3.9, 27.6, 3.88, 2.19]
```

<!-- BENCH:END -->
