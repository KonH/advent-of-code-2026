# Day 9: Peaceful Parlor

[Puzzle page](https://adventofcode.com/2026/day/9) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

The input is a rectangular grid (140 × 140 in my input) that sketches a circuit board. Every tile is either an
**obstruction** `#`, a **known trace piece** or a **damaged** tile `.`. A trace piece is a little wire that leaves
the tile on exactly two of its four sides:

| piece | `\|` | `-` | `F` | `7` | `L` | `J` |
|---|---|---|---|---|---|---|
| connects | up + down | left + right | down + right | down + left | up + right | up + left |
| base cost | 2 | 3 | 5 | 7 | 11 | 13 |

Every damaged tile is also a trace piece – we just do not know which one. Connections are mutual: if a tile connects
to the right, its right neighbour must connect to the left (and vice versa); nothing connects into an obstruction
or off the board. The cost of a tile is `base cost × (1 + row + 1000 × column)` (row and column counted from 0).

Tiny example (the second board of the statement), all pieces known:

```
F-7      F at (0,0): 5 × 1 = 5        - at (0,1): 3 × 1001 = 3003      7 at (0,2): 7 × 2001 = 14007
|#|      | at (1,0): 2 × 2 = 4                                         | at (1,2): 2 × 2002 = 4004
L-J      L at (2,0): 11 × 3 = 33      - at (2,1): 3 × 1003 = 3009      J at (2,2): 13 × 2003 = 26039
```

Total 50104.

* **Part 1** – fill in only the damaged tiles whose shape is **forced** by local reasoning (e.g. a corner tile with
  nothing above and nothing to the left can only be `F`; a tile whose two neighbours already point into it must be
  the piece joining exactly those two sides), repeat until nothing else can be deduced, and add up the costs of all
  known pieces (given + deduced). Undeducible tiles count 0. In the 6 × 6 statement example the top-left `.` must be
  `F`, the `.` left of the top `#` must be `7`, and then the tile between them must be `-` because both neighbours
  already point into it.
* **Part 2** – the real board is one **single closed loop** through every non-obstruction tile. Find the shape of
  every damaged tile so that this holds (the solution is unique) and add up the costs of all tiles.

## Approach

Model the board as a graph of *sides*: each side shared by two neighbouring trace tiles is an edge that is either
**connected**, **not connected** or **unknown**. Every tile keeps two 4-bit masks (`yes` = connected sides,
`no` = blocked sides); the bit order is N, E, S, W, so a piece is just a mask with two bits (`F` = E+S, …).

1. **Parse** into a flat array with a one-tile border of obstructions (stride = width + 2), so neighbours are
   `i ± 1` and `i ± stride` with no bounds checks. Known pieces start with all four sides decided; sides facing an
   obstruction or the border start as `no`.
2. **Local propagation** (a work queue of tiles whose masks changed):
   * *mirroring* – both tiles of a shared side agree on its state;
   * *degree* – if a tile already has two `yes` sides, the other two are `no`; if only two sides are not `no`,
     both are `yes`;
   * *contradiction* – more than two `yes`, or fewer than two possible sides, means the current assumption is wrong.
3. **Part 1:** after propagation, every tile whose four sides are decided has a known shape; sum their costs.
4. **Part 2:** depth-first search over the sides that are still unknown (fixed row-major order, "connected" tried
   first). After each guess the local propagation runs again. A **union-find** over tiles (merged whenever a side
   becomes connected) adds the global rule: connecting two tiles that are already joined closes a cycle, which is
   only allowed if that cycle already contains **every** trace tile. Every change is written to a trail, so a failed
   guess is undone exactly (masks and union-find; union by size without path compression so merges can be undone).
   When no unknown side is left, the board is one loop; its cost is the answer. The search explores the whole tree
   and sums the costs of all solutions – there is exactly one.

**Why it is correct.** The local rules only ever conclude what *every* valid board must satisfy (each piece has exactly
two sides, connections are mutual), so part 1 never deduces a wrong shape and stops exactly when no rule applies any
more – which is what "as many as you can deduce" means. In part 2 every unknown side is eventually tried both ways, so
no solution is missed; a branch is cut only when it violates a rule that every valid board satisfies (degree 2,
mutuality, or a premature closed sub-loop – a single loop through all tiles contains no smaller cycle). When all sides
are decided, every tile has degree 2 and the union-find never closed a short cycle, so the traces form one loop.

**Complexity.** Propagation is amortised O(tiles): each of the ≤ 4·n sides is decided once and every decision
re-queues at most two tiles. The search is exponential in the worst case, but propagation is so strong that on my
input (19 000 trace tiles) only 2 232 sides are still unknown after step 2 and the whole search visits about 1 700
branch points. Each branch point costs the propagation of its consequences plus the undo – in this baseline the undo
also clears the n-sized "queued" flags array, so part 2 is roughly 1 700 × 20 000 byte writes, a few milliseconds in
compiled languages.

### Algorithm

```mermaid
flowchart LR
    IN(["input grid"]) --> PARSE["Parse: flat array with obstruction border,<br/>known pieces → yes/no side masks"]
    PARSE --> PROP
    subgraph PROP["Local propagation (work queue)"]
        direction TB
        Q{"queue empty?"} -- no --> POP["pop tile"]
        POP --> MIR["mirror sides to neighbours"]
        MIR --> DEG["degree rule: 2 yes → rest no;<br/>2 possible → both yes"]
        DEG --> BAD{"&gt;2 yes or &lt;2 possible?"}
        BAD -- no --> Q
    end
    PROP --> P1["Part 1: sum cost × (1 + row + 1000·col)<br/>over tiles with 4 decided sides"]
    PROP --> SEARCH
    subgraph SEARCH["Part 2: DFS over unknown sides"]
        direction TB
        NEXT{"unknown side left?"} -- yes --> GUESS["guess connected, then not connected"]
        GUESS --> UF{"union-find: closes a cycle<br/>that misses some tile?"}
        UF -- no --> RP["run local propagation"]
        RP -- ok --> NEXT
        UF -- yes --> UNDO["undo via trail"]
        RP -- contradiction --> UNDO
        NEXT -- no --> LOOP["single loop found: sum all costs"]
    end
    SEARCH --> P2["Part 2 answer"]
```

### Worked example

The 6 × 6 statement board (rows 0–5):

```
...#..        step 1: (0,0) has no north and no west neighbour → only E+S possible → F
......        step 2: (0,2) has no north and an obstruction east  → only S+W possible → 7
F...F.        step 3: (0,1): its west neighbour F and east neighbour 7 both connect into it → E+W = -
L..7..        … the queue keeps applying the same two rules until nothing changes:
......
...#..        F-7#F7 / L..... / F..JF. / L..7.. / F..... / L-J#LJ   → part 1 = 290521
```

For part 2 the search starts from that state and takes the unknown sides in row-major order. Each guess
("connected" first) is followed by propagation; a guess dies when it gives some tile a third connection, leaves a
tile with fewer than two possible sides, or makes the union-find close a small loop (for example around the 2 × 2
block in the top-left corner) that does not contain all 34 trace tiles. Such a guess is undone from the trail and
the other value is taken. After a handful of branch points (7 on the larger statement example) every side is decided
and the unique loop

```
F-7#F7
L7|FJ|
FJLJFJ
L7F7L7
FJ|L7|
L-J#LJ
```

costs 662985.

## Implementation notes per language

The same algorithm everywhere: part 1 runs the plain propagation (`deduce`), part 2 a `LoopSearch` object with
`yes`/`no`/`queued` byte arrays, a FIFO queue, a change trail and an undoable union-find.

| | C# (.NET 10) – AOT and JIT | C++23 | Go |
|---|---|---|---|
| Parse | `string.Split` with `RemoveEmptyEntries \| TrimEntries`, `sealed class Board` with flat `byte[]` arrays, `switch` expression for the port masks | `std::views::split('\n')` over a `string_view`, `struct Board` of `std::vector<std::uint8_t>` | `strings.Split` + `strings.TrimSpace`, `Board` struct of `[]uint8` |
| Part 1 | `Queue<int>`, `ReadOnlySpan<int>` collection expressions for the directions, `BitOperations.PopCount` | `std::deque<int>`, `std::popcount` | slice used as a queue, `bits.OnesCount8` |
| Part 2 | `LoopSearch` class: `List<int>` queue with a head index, `List<(int Cell, byte Yes, byte No)>` trail of value tuples, recursive `Search` with `ref long` total | `LoopSearch` class: `std::vector` queue/trail of `Change` structs, recursive member `search` | `loopSearch` struct with methods, slices for queue/trail, `snapshot` struct, recursive `search` |
| Tests | `--self-test`: part 1 and part 2 of the three statement boards | `--self-test`: same | `go test`: same |

C# (AOT) vs C# (JIT): same sources; AOT is a self-contained Native AOT executable, JIT is the ordinary
framework-dependent Release build. In process they are practically equal (≈ 6.3 ms vs 6.4 ms for parse + both
parts): the hot code is small loops over byte arrays that the tiered JIT fully optimises during the 600 ms warm-up,
and AOT compiles the same IL with the same back end. The whole-process numbers differ a lot: ≈ 10 ms and 7.8 MB for
AOT versus ≈ 63 ms and 34.5 MB for JIT, which has to load the runtime and JIT-compile everything on start-up.

| | Rust | Python | Haskell |
|---|---|---|---|
| Parse | `str::lines` + `trim` + `filter` → `Vec<&str>`, `Board` struct with `Vec<u8>` | list comprehension of stripped lines, `bytearray` grid in a `Board` class | `lines` + list comprehension into `accumArray` `UArray Int Word8` |
| Part 1 | `VecDeque`, `count_ones` | the part 2 `Solver` without the search (`initial()`), `int.bit_count` | `Data.Sequence` queue over `STUArray`s in `runST` |
| Part 2 | `LoopSearch<'a>` borrowing the board, `Vec` trail, `bool` returns instead of exceptions | `Solver` class, `deque`, a `Contradiction` exception unwinds a failed guess | `ST` monad with `STUArray`s for masks, queue, trail and union-find; edges in `UArray`s; explicit loops for undo |
| Tests | `cargo test` | `unittest` (`test_solution.py`) | `--self-test` in the binary |

Differences between the languages: the data layout (flat byte arrays with a border) is identical, so the compiled
languages land close together. Rust and C++ are fastest (≈ 4.5–4.7 ms for everything), C# ≈ 40 % behind, Go ≈ 2×
(bounds checks and a less aggressive optimiser in the recursive search). Haskell's part 1 is fine (5 ms), but its
part 2 is ≈ 80× slower than C++: every array access goes through the `ST` monad with boxed loop state and bounds
checks, and the per-branch undo walks the trail one element at a time. (The first Haskell version used `!!` on a
list of edges and lost an early "contradiction" result, which made it explore far more branches – fixed before the
benchmark.) Python is the slowest by far (≈ 1.5 s for part 2): each branch point clears a 20 000-byte array in a
Python loop and every side change is several interpreted operations plus an exception on failure.

## Results

| Part | Result |
|---|---|
| 1 | ⭐ accepted |
| 2 | ⭐ accepted |

All implementations (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell) produce identical answers on the real input
(answers are not published because the input is private).

Benchmark summary: Rust and C++ share the top – C++ has the best part 2 and total (4.52 ms), Rust the best part 1
and the smallest process (5.0 MB peak RSS). C# AOT and JIT are equal in process; JIT pays ≈ 50 ms and 27 MB extra
for runtime start-up. Haskell (≈ 270 ms) and Python (≈ 1.6 s) are far behind because of part 2's search. Points
(generated below): Speed is weighted – part 1 best +0.25 / worst −0.25, part 2 best +0.25 / worst −0.25, total
parse + part 1 + part 2 best +0.5 / worst −0.5; Memory (peak RSS) best +1 / worst −1; ties on the displayed value
share the points.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-09T09:39:32+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.18.66+.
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
| C# (AOT) | 127.8 | 1788.2 | 4353.2 | 6269.3 | 10.08 ± 0.86 | 8.63 | 7.8 |
| C# (JIT) | 111.0 | 1803.6 | 4464.1 | 6378.6 | 63.25 ± 5.36 | 57.40 | 34.5 |
| C++ | 119.3 | 1324.2 | 3077.4 | 4520.9 | 6.23 ± 0.73 | 5.51 | 5.2 |
| Go | 124.9 | 2223.1 | 7662.1 | 10010.0 | 12.97 ± 1.62 | 11.00 | 10.8 |
| Rust | 81.84 | 1222.6 | 3356.4 | 4660.8 | 6.11 ± 0.47 | 5.43 | 5.0 |
| Python | 1858.4 | 70541.9 | 1544043.7 | 1616443.9 | 1593.41 ± 65.87 | 1514.40 | 20.5 |
| Haskell | 1644.6 | 5310.6 | 263222.9 | 270178.1 | 284.98 ± 5.72 | 272.19 | 26.7 |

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
    title "Day 9: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 6.27", "C# (JIT) 6.38", "C++ 4.52", "Go 10", "Rust 4.66", "Python 1616.4", "Haskell 270.2"]
    y-axis "time, ms" 0 --> 2000
    bar [6.27, 6.38, -2000, 10.0, 4.66, -2000, 270.2]
    bar [-2000, -2000, 4.52, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 1616.4, -2000]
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
    title "Day 9: parse, in-process median (ms)"
    x-axis ["C# (AOT) 0.13", "C# (JIT) 0.11", "C++ 0.12", "Go 0.12", "Rust 0.082", "Python 1.86", "Haskell 1.64"]
    y-axis "time, ms" 0 --> 3
    bar [0.13, 0.11, 0.12, 0.12, -3, -3, 1.64]
    bar [-3, -3, -3, -3, 0.082, -3, -3]
    bar [-3, -3, -3, -3, -3, 1.86, -3]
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
    title "Day 9: part 1, in-process median (ms)"
    x-axis ["C# (AOT) 1.79", "C# (JIT) 1.8", "C++ 1.32", "Go 2.22", "Rust 1.22", "Python 70.5", "Haskell 5.31"]
    y-axis "time, ms" 0 --> 90
    bar [1.79, 1.8, 1.32, 2.22, -90, -90, 5.31]
    bar [-90, -90, -90, -90, 1.22, -90, -90]
    bar [-90, -90, -90, -90, -90, 70.5, -90]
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
    title "Day 9: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 4.35", "C# (JIT) 4.46", "C++ 3.08", "Go 7.66", "Rust 3.36", "Python 1544", "Haskell 263.2"]
    y-axis "time, ms" 0 --> 2000
    bar [4.35, 4.46, -2000, 7.66, 3.36, -2000, 263.2]
    bar [-2000, -2000, 3.08, -2000, -2000, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 1544.0, -2000]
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
    title "Day 9: whole process, mean (ms)"
    x-axis ["C# (AOT) 10.1", "C# (JIT) 63.3", "C++ 6.23", "Go 13", "Rust 6.11", "Python 1593.4", "Haskell 285"]
    y-axis "time, ms" 0 --> 2000
    bar [10.1, 63.3, 6.23, 13.0, -2000, -2000, 285.0]
    bar [-2000, -2000, -2000, -2000, 6.11, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 1593.4, -2000]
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
    title "Day 9: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 7.8", "C# (JIT) 34.5", "C++ 5.2", "Go 10.8", "Rust 5", "Python 20.5", "Haskell 26.7"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [7.8, -40, 5.2, 10.8, -40, 20.5, 26.7]
    bar [-40, -40, -40, -40, 5.0, -40, -40]
    bar [-40, 34.5, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 6269.3 | 0 | 0 | 0 | **0** | 7.8 | **0** | **0** |
| C# (JIT) | 6378.6 | 0 | 0 | 0 | **0** | 34.5 | **−1** | **−1** |
| C++ | 4520.9 | 0 | +0.25 | +0.5 | **+0.75** | 5.2 | **0** | **+0.75** |
| Go | 10010.0 | 0 | 0 | 0 | **0** | 10.8 | **0** | **0** |
| Rust | 4660.8 | +0.25 | 0 | 0 | **+0.25** | 5.0 | **+1** | **+1.25** |
| Python | 1616443.9 | −0.25 | −0.25 | −0.5 | **−1** | 20.5 | **0** | **−1** |
| Haskell | 270178.1 | 0 | 0 | 0 | **0** | 26.7 | **0** | **0** |

<!-- BENCH:END -->
