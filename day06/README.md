# Day 6: Obscured Airfield

[Puzzle page](https://adventofcode.com/2026/day/6) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

A new airfield lighting system is a **square grid of lights**; every light is wired to its direct up/down/left/right
neighbours. The lights arrived "tangled": the manual (the input) only says which light is wired to which, one line
per light, `ID-neighbour,neighbour,…`. A wire listed once counts in both directions, and the lines come in random
order. Nothing in the input says *where* a light sits – the layout has to be reconstructed from the wiring alone.
My input has 1 681 lights (a 41 × 41 square) with ids between 1 and 2026.

A tiny example (the one from the statement):

```
7-8          which unfolds into         4--9--2
6-9,8                                   |  |  |
1-4,6                                   1--6--5
5-7,6,2                                 |  |  |
9-2,4                                   3--8--7
3-1
8-3
```

* **Part 1** – which light is in the **exact middle** of the square? In the example it is `6` (the only light with
  four wires is a strong hint, but in a big grid there are many lights with four wires).
* **Part 2** – the square must also be placed on a plane in the **right orientation**: lights 1, 2 and 3 have to land
  on three given coordinates (on my statement page `47,30`, `29,59` and `56,35`). The square may need to be
  rotated and/or mirrored, and neighbouring lights are always the same distance apart. The answer is the
  `x,y` coordinates of light **2026** – a text answer, not a number. In the example, with 1 → `11,20`,
  2 → `10,22`, 3 → `12,20`, light 7 ends up at `12,22`.

## Approach

The key observation: in a grid, the number of wires on the shortest path between two lights (the *graph distance*)
equals their **Manhattan distance** `|Δrow| + |Δcol|`. So two breadth-first searches from two corners give every
light its row and column.

1. **Parse** – each line `a-b,c,…` becomes undirected edges; they are stored as an adjacency list indexed directly
   by light id (ids are small, ≤ 2026), duplicates are skipped. The list of ids that occur is kept as well.
2. **Size and corners** – the grid has `V` lights, so its side is `n = √V` (41). The **corners** are the only
   lights with exactly two wires (border lights have three, inner lights four).
3. **BFS from corner A** (the first corner found) gives `dA` for every light. Put A at `(0, 0)`.
4. **Pick corner B next to A** – a corner with `dA = n − 1` (the opposite corner is at `2(n − 1)`). Put B at
   `(0, n − 1)`; choosing either of the two candidates only mirrors the picture, which is fine.
5. **BFS from B** gives `dB`. For a light at `(r, c)`: `dA = r + c` and `dB = r + (n − 1 − c)`, so
   `r = (dA + dB − (n − 1)) / 2` and `c = (dA − dB + (n − 1)) / 2`. Fill an `n × n` array with the ids.
6. **Part 1** – the light at `(n/2, n/2)` (with odd `n` that is exactly the middle).
7. **Part 2** – our layout is correct up to one of the **8 symmetries of a square** (4 rotations × optional
   mirror). Each symmetry is "maybe swap the axes, then maybe flip the sign of x and/or y" applied to a grid offset.
   For each of the 8: take light 1 as the origin, map the grid offset of light 2 through the symmetry, derive the
   spacing (plane units per wire) from it, and check that **all** anchors (1, 2, 3) land exactly on their target
   coordinates. The one symmetry that fits places light 2026: `target(1) + spacing · symmetry(offset of 2026)`.

### Algorithm

```mermaid
flowchart TB
    IN(["input file"]) --> PARSE["<b>Parse</b><br/>a-b,c,… → undirected edges,<br/>adjacency list indexed by id"]
    PARSE --> UNTANGLE

    subgraph UNTANGLE ["Untangle (shared by both parts)"]
        direction LR
        U1["n = √(number of lights)<br/>corners = lights with 2 wires"] --> U2["dA = BFS(corner A)"]
        U2 --> U3["B = corner with dA = n−1<br/>(adjacent to A)"]
        U3 --> U4["dB = BFS(B)"]
        U4 --> U5["every light:<br/>r = (dA+dB−(n−1))/2<br/>c = (dA−dB+(n−1))/2<br/>→ grid n×n of ids"]
    end

    UNTANGLE --> P1(["<b>Part 1</b><br/>grid[n/2][n/2]"])
    UNTANGLE --> P2A["<b>Part 2</b><br/>next of 8 symmetries<br/>(swap axes? flip x? flip y?)"]
    P2A --> P2B["spacing from<br/>light 1 → light 2"]
    P2B --> P2C{"lights 1, 2, 3 all<br/>land on their<br/>coordinates?"}
    P2C -- no --> P2A
    P2C -- yes --> P2R(["Part 2 = target(1) + spacing ·<br/>sym(offset of 2026), printed as x,y"])
```

### Worked example

The example above. Ids in first-seen order are 7, 8, 6, 9, 1, 4, 5, 2, 3; `V = 9`, so `n = 3`; the corners
(two wires) are 7, 4, 2, 3. Corner A = 7. The corners with `dA = n − 1 = 2` are 2 and 3; the first one, B = 2,
is used.

| light | dA (from 7) | dB (from 2) | r = (dA+dB−2)/2 | c = (dA−dB+2)/2 |
|--:|--:|--:|--:|--:|
| 7 | 0 | 2 | 0 | 0 |
| 5 | 1 | 1 | 0 | 1 |
| 2 | 2 | 0 | 0 | 2 |
| 8 | 1 | 3 | 1 | 0 |
| 6 | 2 | 2 | 1 | 1 |
| 9 | 3 | 1 | 1 | 2 |
| 3 | 2 | 4 | 2 | 0 |
| 1 | 3 | 3 | 2 | 1 |
| 4 | 4 | 2 | 2 | 2 |

The reconstructed grid is `7 5 2 / 8 6 9 / 3 1 4` – the statement's picture rotated by 180° and mirrored along the
diagonal, which is just as valid. **Part 1**: the middle `(1, 1)` is light **6**.

**Part 2** (example anchors 1 → `11,20`, 2 → `10,22`, 3 → `12,20`): light 1 is at grid `(2, 1)`, so the grid
offsets are 2 → `(−2, +1)`, 3 → `(0, −1)`, 7 → `(−2, −1)`. The required plane offsets are
2 → `(−1, +2)` and 3 → `(+1, 0)`. Of the eight symmetries only "swap axes, flip x, flip y"
(`(dr, dc) → (−dc, −dr)`) works: 2 → `(−1, +2)` gives spacing 1, and 3 → `(+1, 0)` matches too. Light 7: `(−2, −1) → (+1, +2)`, so it lands at
`11 + 1, 20 + 2` = **`12,22`**, as in the statement. (The tests also check the same example with every coordinate
doubled around the origin, i.e. spacing 2.)

### Why it is correct

* *Corners*: in an `n × n` grid with `n ≥ 2`, a light has 4 neighbours inside, 3 on a side and 2 only in a corner.
* *Distance = Manhattan distance*: every wire changes the row or the column by exactly 1, so no path is shorter
  than `|Δr| + |Δc|`; a staircase path (first along the row, then along the column) has exactly that length. BFS
  computes shortest path lengths in an unweighted graph.
* *Unique position*: with A at `(0, 0)` and B at `(0, n − 1)` the two equations `dA = r + c`, `dB = r + n − 1 − c`
  have exactly one solution `(r, c)`; two different lights cannot get the same cell. The layout we get differs from
  "the real one" only by a symmetry of the square, because the choice of which corner is `(0, 0)` and which
  neighbouring corner lies on the first row is arbitrary – and all those choices are symmetries.
* *Middle*: symmetries of the square map the centre cell to itself, so part 1 does not depend on the orientation.
* *Part 2*: anchor 1 fixes the shift. The 8 symmetries send the grid offset of light 2 to 8 different vectors
  (unless it lies on an axis or a diagonal), so anchor 2 fixes the symmetry and the spacing; anchor 3 removes the
  remaining mirror ambiguity in the special cases. Checking all 8 symmetries against all three anchors therefore
  finds exactly the right placement (and the code fails loudly if none fits).

### Complexity and why it is fast

`V` lights and `E` wires (`V = 1 681`, `E = 3 280` in my input). Parsing is linear in the
input size (the duplicate check scans an adjacency list of at most 4 entries). Each BFS is `O(V + E)`; there are two
per part. Part 2 adds 8 × 3 tiny checks. So everything is linear – about a quarter of a millisecond in total, of
which parsing (≈ 175–250 µs) is the largest share: building ~1 700 small adjacency lists means many small
allocations, while a BFS over 1 681 nodes is only ≈ 20 µs. Part 1 and part 2 each run the untangling themselves (the
harness times them separately), which is why they cost about the same.

## Implementation notes per language

| | C# (.NET 10) – AOT and JIT | C++23 | Go |
|---|---|---|---|
| Parse | `ReadOnlySpan<char>.EnumerateLines()`, span `Split(',')` into ranges, `int.Parse(span)`; `List<int>[]` indexed by id with a local `Link` function | `std::views::split` over a `string_view` (lines, then commas), `std::from_chars`; `std::vector<std::vector<int>>` + `std::ranges::find` for duplicates | `strings.Lines`, `strings.Cut`, `strings.SplitSeq` (Go 1.24 iterators), `strconv.Atoi`; `[][]int` + `slices.Contains` |
| Model | `sealed record Graph`, `sealed record Grid` with an indexer `grid[r, c]` | `struct Graph`, `struct Grid` with a C++23 multidimensional `operator[](r, c)` | `Input` / `Grid` structs, `Grid.At(r, c)` |
| BFS | `Queue<int>` + `int[]` distances (`Array.Fill(-1)`) | `std::queue<int>` + `std::vector<int>(…, −1)` | slice used as a queue (`queue = queue[1:]`) |
| Untangle | LINQ `Where` / `First` to find the corners | `std::ranges::find_if` | `slices.IndexFunc` |
| Part 2 | `readonly record struct Orientation` with `All` built by a LINQ query, tuple returns `(X, Y)`, `anchors.All(…)`; answer via string interpolation | `constexpr` `Orientation` table built by an immediately-invoked `constexpr` lambda, `std::span<const Anchor>`, `std::ranges::all_of`, `std::format` | `Orientation` struct with an `Apply` method, multiple return values, `strconv.Itoa` |
| Tests | `--self-test`: example size, corners, part 1 (6), part 2 (12,22), part 2 with spacing 2 | `--self-test`: same examples | `go test`: same examples + every wire must join grid neighbours in the reconstructed layout |

This is the first day with a **text answer** (`x,y`), so `Part2` returns a string in all six languages; the only
harness change is that the benchmark loop folds the string *length* into its anti-optimisation sink.

**Language differences.** The algorithm and the data layout are the same everywhere (adjacency lists indexed by
id, two BFS, a dense `n × n` array). C++ is the fastest in every phase: `from_chars` and `string_view` splitting
never allocate, and `std::vector` growth is cheap. Go is slowest at parsing: each of the ~1 700 small `[]int`
slices is a separate GC-managed allocation, and the `[]int` of edges grows by doubling; its BFS is close to C#.
C# parse is allocation-heavy too (one `List<int>` object + backing array per light), but its allocator is a
fast bump-pointer.

**C# (AOT) vs C# (JIT)** use exactly the same sources. AOT is the self-contained Native AOT executable (machine code
produced at build time, no JIT, no runtime to load); JIT is the ordinary framework-dependent Release build whose
methods are compiled on first call and later recompiled by the tiered JIT with dynamic PGO. After the 600 ms warm-up
the JIT build is **faster in process** (304 µs vs 357 µs – PGO-guided inlining/devirtualisation of the `List<int>`
and `Queue<int>` calls in the hot loops and better code for span parsing), almost as fast as C++. As a whole process
it is the opposite: ~48 ms (runtime start-up and JIT compilation) versus 2.4 ms for AOT, and 30.4 MB of peak memory
versus 3.9 MB.

### Rust, Python and Haskell

**Rust, Python and Haskell** implement exactly the same algorithm. Rust is written with iterators, `enum`/`match` and
the standard collections, without `unsafe` or external crates; Python is plain, readable standard-library code (no
NumPy); Haskell is pure functional code with strict containers, and its benchmark harness forces every result with
`Control.DeepSeq.force` so laziness cannot skip work.

| | Rust | Python | Haskell |
|---|---|---|---|
| Wiring | `Vec<Vec<usize>>` adjacency indexed by light id + list of ids | `@dataclass` with a `dict[int, list[int]]` | record with `IntMap [Int]` adjacency |
| BFS | `VecDeque`, distances as `Vec<Option<usize>>` | `collections.deque`, distances in a `dict` | `Data.Sequence` as the queue, distances in an `IntMap` |
| Grid size | integer square root of the light count | `math.isqrt` | `round (sqrt …)` |
| Part 2 placement | `place()` from the three anchor lights, answer formatted as `x,y` | same, f-string | same, `show` |
| Tests | `cargo test` | `unittest` | `--self-test` |

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All seven implementations (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell) produce identical answers on the real input (answers are not
published because the input is private).

**Benchmark summary** (details, charts and points below).

* In-process total (parse + part 1 + part 2): C++ 280 µs, C# (JIT) 304 µs, Rust 317 µs, C# (AOT) 357 µs, Go 420 µs,
  Python 3.8 ms, **Haskell 11.6 ms**. Parsing is about two thirds of the cost in the compiled languages. Haskell is
  slowest: parsing `String` input and the `IntMap`/`Seq` based BFS allocate heavily (6.4 ms of parse alone).
* Whole process: Rust 1.2 ms, C++ 1.6 ms, Go 2.2 ms, C# (AOT) 2.4 ms, Haskell 18 ms, Python 33 ms, **C# (JIT) 48 ms**.
* Peak memory: Rust 2.3 MB, Go 2.8 MB, C++ 3.8 MB, C# (AOT) 3.9 MB, Haskell 11.1 MB, Python 12.6 MB, **C# (JIT) 30 MB**.
* Points: speed – C++ +1, Haskell −1; memory – Rust +1, C# (JIT) −1.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-07T08:04:19+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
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
| C# (AOT) | 213.1 | 68.79 | 75.49 | 357.4 | 2.35 ± 0.29 | 1.71 | 3.9 |
| C# (JIT) | 181.6 | 57.69 | 64.36 | 303.7 | 47.81 ± 4.21 | 43.86 | 30.4 |
| C++ | 187.0 | 44.09 | 49.10 | 280.2 | 1.59 ± 0.38 | 1.22 | 3.8 |
| Go | 274.6 | 70.10 | 74.93 | 419.6 | 2.20 ± 0.40 | 1.57 | 2.8 |
| Rust | 202.2 | 59.70 | 54.76 | 316.6 | 1.23 ± 1.21 | 0.89 | 2.3 |
| Python | 1305.9 | 1293.1 | 1220.5 | 3819.5 | 32.54 ± 2.72 | 29.09 | 12.6 |
| Haskell | 6391.6 | 2695.9 | 2510.7 | 11598.3 | 18.19 ± 1.21 | 15.49 | 11.1 |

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
    title "Day 6: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 0.36", "C# (JIT) 0.3", "C++ 0.28", "Go 0.42", "Rust 0.32", "Python 3.82", "Haskell 11.6"]
    y-axis "time, ms" 0 --> 20
    bar [0.36, 0.3, -20, 0.42, 0.32, 3.82, -20]
    bar [-20, -20, 0.28, -20, -20, -20, -20]
    bar [-20, -20, -20, -20, -20, -20, 11.6]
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
    title "Day 6: parse, in-process median (ms)"
    x-axis ["C# (AOT) 0.21", "C# (JIT) 0.18", "C++ 0.19", "Go 0.27", "Rust 0.2", "Python 1.31", "Haskell 6.39"]
    y-axis "time, ms" 0 --> 8
    bar [0.21, -8, 0.19, 0.27, 0.2, 1.31, -8]
    bar [-8, 0.18, -8, -8, -8, -8, -8]
    bar [-8, -8, -8, -8, -8, -8, 6.39]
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
    title "Day 6: part 1, in-process median (ms)"
    x-axis ["C# (AOT) 0.069", "C# (JIT) 0.058", "C++ 0.044", "Go 0.07", "Rust 0.06", "Python 1.29", "Haskell 2.7"]
    y-axis "time, ms" 0 --> 4
    bar [0.069, 0.058, -4, 0.07, 0.06, 1.29, -4]
    bar [-4, -4, 0.044, -4, -4, -4, -4]
    bar [-4, -4, -4, -4, -4, -4, 2.7]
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
    title "Day 6: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 0.075", "C# (JIT) 0.064", "C++ 0.049", "Go 0.075", "Rust 0.055", "Python 1.22", "Haskell 2.51"]
    y-axis "time, ms" 0 --> 3
    bar [0.075, 0.064, -3, 0.075, 0.055, 1.22, -3]
    bar [-3, -3, 0.049, -3, -3, -3, -3]
    bar [-3, -3, -3, -3, -3, -3, 2.51]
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
    title "Day 6: whole process, mean (ms)"
    x-axis ["C# (AOT) 2.35", "C# (JIT) 47.8", "C++ 1.59", "Go 2.2", "Rust 1.23", "Python 32.5", "Haskell 18.2"]
    y-axis "time, ms" 0 --> 60
    bar [2.35, -60, 1.59, 2.2, -60, 32.5, 18.2]
    bar [-60, -60, -60, -60, 1.23, -60, -60]
    bar [-60, 47.8, -60, -60, -60, -60, -60]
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
    title "Day 6: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 3.9", "C# (JIT) 30.4", "C++ 3.8", "Go 2.8", "Rust 2.3", "Python 12.6", "Haskell 11.1"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [3.9, -40, 3.8, 2.8, -40, 12.6, 11.1]
    bar [-40, -40, -40, -40, 2.3, -40, -40]
    bar [-40, 30.4, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 357.4 | 0 | 0 | 0 | **0** | 3.9 | **0** | **0** |
| C# (JIT) | 303.7 | 0 | 0 | 0 | **0** | 30.4 | **−1** | **−1** |
| C++ | 280.2 | +0.25 | +0.25 | +0.5 | **+1** | 3.8 | **0** | **+1** |
| Go | 419.6 | 0 | 0 | 0 | **0** | 2.8 | **0** | **0** |
| Rust | 316.6 | 0 | 0 | 0 | **0** | 2.3 | **+1** | **+1** |
| Python | 3819.5 | 0 | 0 | 0 | **0** | 12.6 | **0** | **0** |
| Haskell | 11598.3 | −0.25 | −0.25 | −0.5 | **−1** | 11.1 | **0** | **−1** |

<!-- BENCH:END -->
