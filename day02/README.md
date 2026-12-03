# Day 2: Fulminating Farmland

[Puzzle page](https://adventofcode.com/2026/day/2) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

Waypoints along a track repeat in a fixed cycle of six colours (`r o y g b v`), and a robot starts on a red one.
The input is one long line of colour letters – the robot's program. Each instruction moves the robot forward to the
*next* waypoint of that colour, so the step length is 1…6 (asking for the colour it is already on costs a full lap of 6).

* **Part 1** – total distance travelled when the program is executed as written.
* **Part 2** – the instructions may be reordered: at every move the robot takes the remaining instruction that moves
  it the farthest. Compute the total distance of that greedy reordering.

## Approach

Map letters to indexes 0…5. The distance from colour `p` to colour `c` is `(c − p) mod 6`, with 0 replaced by 6.

* **Part 1** – a single fold over the program, O(n).
* **Part 2** – only the *multiset* of colours matters. Standing on colour `p`, the best instruction is always `p`
  itself (distance 6), so every remaining `p` is consumed at once (`6 · count[p]`). After that the best choice is the
  nearest colour *behind* `p` in the cycle (`p−1` → 5, `p−2` → 4, …); the robot moves there and drains that colour.
  Each colour is drained once, so the whole part runs in O(6²) after an O(n) count – no simulation of individual
  steps is needed.

## Implementation notes per language

| | C# (.NET, Native AOT) | C++23 | Go |
|---|---|---|---|
| Parse | LINQ `Select` with `string.IndexOf` and a pattern (`is var i and >= 0`) that throws on bad input | `constexpr` 256-entry lookup table built by an immediately invoked lambda | `strings.IndexRune` over the runes |
| Step distance | private static `Step` | `constexpr step` with a `static_assert` check | small `step` function |
| Part 2 counts | `Span<long>` on the stack (`stackalloc`) | `std::array`, `std::exchange` to drain, `std::optional<int>` for "next colour" | fixed-size array `[len(palette)]int64`, `-1` sentinel |
| Tests | `--self-test` (all statement examples) | `--self-test` | `go test` table tests |

Differences: the algorithm is identical; the languages differ mostly in how "no next colour" is expressed
(`int?` pattern matching in C#, `std::optional` in C++, a sentinel in Go) and in parsing – C++ does a branch-free
table lookup computed at compile time, which is why its parse phase is the fastest.

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All three implementations produce identical answers on the real input (answers are not published
because the input is private).

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-03T08:36:32+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
Toolchains: .NET 10.0.404 (Native AOT), g++ (Debian 14.2.0-19) 14.2.0, go version go1.27.3 linux/amd64.

* **In-process**: the input file is read once, then parse / part 1 / part 2 are each timed separately
  over 1000 iterations with the language's monotonic clock; the **median** is reported.
* **Process**: `hyperfine 1.19.0` with `-N --warmup 5 --min-runs 30`, i.e. full program run
  (process start-up, runtime init, file read, parse, both parts, output).

| Language | Parse, µs | Part 1, µs | Part 2, µs | Parse+P1+P2, µs | Process mean ± σ, ms | Process min, ms |
|---|---:|---:|---:|---:|---:|---:|
| C# | 13.99 | 1.06 | 0.615 | 15.67 | 1.63 ± 0.28 | 1.14 |
| C++ | 1.76 | 1.01 | 0.551 | 3.33 | 1.05 ± 0.16 | 0.74 |
| Go | 5.77 | 1.24 | 0.607 | 7.62 | 1.21 ± 0.37 | 0.80 |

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
    title "Day 2: parse, in-process median (µs, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, µs" 0 --> 20
    bar [14.0, 1.77, 5.77]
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
    title "Day 2: part 1, in-process median (µs, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, µs" 0 --> 2
    bar [1.06, 1.01, 1.24]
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
    title "Day 2: part 2, in-process median (µs, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, µs" 0 --> 1
    bar [0.61, 0.55, 0.61]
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
    title "Day 2: whole process, hyperfine mean (ms, lower is better)"
    x-axis ["C#", "C++", "Go"]
    y-axis "time, ms" 0 --> 2
    bar [1.63, 1.05, 1.21]
```

<!-- BENCH:END -->
