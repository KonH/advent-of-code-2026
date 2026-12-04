# Day 4: Perilous Pier

[Puzzle page](https://adventofcode.com/2026/day/4) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

Each input line is a damaged barcode: a string over six color letters (`r o y g b v`) where `?` marks a position
whose color is unknown and may be anything. A printer takes a short program of colors and repeats it cyclically
until the barcode length is reached.

* **Part 1** – for every barcode find the shortest program whose cyclic repetition matches all known colors, and
  sum those lengths (4 010 short barcodes, at most 8 characters each).
* **Part 2** – the line breaks were accidental: the whole file is a single barcode (20 000 characters); find the
  shortest program for it.

## Approach

A program of length `p` reproduces the barcode exactly when, for every residue `r` in `0..p-1`, all *known* colors at
positions `r, r+p, r+2p, …` are the same (unknown positions in that class can take whatever color the program slot
gets; a class with only `?` is free). So the answer for one barcode is the smallest `p` passing that test, and
`p = length` always passes (a fully unknown barcode still needs one instruction).

Both parts use the same function `MinPeriod`: try `p = 1, 2, …`, and for each `p` walk every residue class,
remembering the first known color and stopping at the first conflict. Part 1 sums it over the lines; part 2 runs it
once on the concatenation of all lines. A wrong `p` is usually rejected after a handful of characters, so part 2
is far below the `O(n · answer)` worst case: around 150 µs for 20 000 characters with an answer in the
low thousands. (An FFT-based "set of conflicting distances" solution would be asymptotically better but is not
needed at this size.)

The Go tests also cross-check `MinPeriod` against an independent "print and compare" brute force on 2 000 random
barcodes built from a planted period plus noise.

## Implementation notes per language

| | C# (.NET, Native AOT) | C++23 | Go |
|---|---|---|---|
| Parse | `string.Split` with `RemoveEmptyEntries \| TrimEntries` → `string[]` | `std::views::split('\n')` → `std::vector<std::string>` (short strings stay in SSO buffers) | `strings.Fields` → `[]string` |
| Period test | `Fits(ReadOnlySpan<char>, int)` with nested `for` loops | `fits(std::string_view, size_t)` | `Fits(string, int)` with a `switch` on the three cases |
| Part 1 | LINQ `input.Sum(code => (long)MinPeriod(code))` | `std::transform_reduce` | plain `for … range` loop |
| Part 2 | `MinPeriod(string.Concat(input))` | `input \| std::views::join \| std::ranges::to<std::string>()` | `MinPeriod(strings.Join(in, ""))` |
| Tests | `--self-test`: per-barcode example lengths, part 1 and part 2 examples | `--self-test`: same examples | `go test`: same examples + random cross-check vs. brute force |

Differences: the algorithm and the loop structure are identical, so the timings are close and mostly reflect
parsing and code generation details. All three are within about 20 % of each other in-process (≈0.35–0.42 ms for
parse + both parts). Go is fastest overall here: `strings.Fields` produces substrings that share the input
buffer (no copying), while C# allocates a `string` per line and C++ copies each line into a `std::string`.
In part 2 C++ is a bit slower than C#/Go; the inner loop is the same, so the difference is in code generation
for the strided scan rather than in the algorithm. For whole-process time Go and C++ (≈1.6 ms) beat C# Native AOT
(≈2.1 ms), whose runtime start-up dominates a sub-millisecond workload.

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All three implementations produce identical answers on the real input (answers are not published
because the input is private).

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-04T06:27:19+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
Toolchains: .NET 10.0.404 (Native AOT), g++ (Debian 14.2.0-19) 14.2.0, go version go1.27.3 linux/amd64.

* **In-process**: the input file is read once, then parse / part 1 / part 2 are each timed separately
  over 1000 iterations with the language's monotonic clock; the **median** is reported.
* **Process**: `hyperfine 1.19.0` with `-N --warmup 5 --min-runs 30`, i.e. full program run
  (process start-up, runtime init, file read, parse, both parts, output).

| Implementation | Parse, µs | Part 1, µs | Part 2, µs | Parse+P1+P2, µs | Process mean ± σ, ms | Process min, ms |
|---|---:|---:|---:|---:|---:|---:|
| C# | 79.25 | 155.7 | 154.6 | 389.5 | 2.09 ± 0.22 | 1.61 |
| C++ | 87.81 | 139.5 | 197.1 | 424.3 | 1.62 ± 0.16 | 1.30 |
| Go | 66.28 | 131.8 | 154.5 | 352.6 | 1.55 ± 0.20 | 1.18 |

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 600
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 4: parse, in-process median (µs, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, µs" 0 --> 200
    bar [79.2, 87.8, 66.3]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 600
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 4: part 1, in-process median (µs, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, µs" 0 --> 200
    bar [155.7, 139.5, 131.8]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 600
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 4: part 2, in-process median (µs, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, µs" 0 --> 300
    bar [154.6, 197.1, 154.5]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: true
    width: 600
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc"
---
xychart-beta
    title "Day 4: whole process, hyperfine mean (ms, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, ms" 0 --> 3
    bar [2.09, 1.62, 1.55]
```

<!-- BENCH:END -->
