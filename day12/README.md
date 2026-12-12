# Day 12: Unfathomable Workshop

[Puzzle page](https://adventofcode.com/2026/day/12) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

The input is a catalogue of **room types** (36 in my input, 4 in the statement's example). Every room type has a
one-character name and two square diagrams of the same size `n` (`n = 19` in my input, 5 in the example):

* a **recursive** diagram – an `n × n` grid of room *names*: "deploy this room here" for every cell;
* a **mundane** diagram – an `n × n` grid of walls `#` and floor `.`. Every mundane room has exactly one doorway in
  the middle of each of its four outer walls.

The workshop starts as one room `T` in recursive mode (its grid of names). A **recursive expansion** replaces every
name in the current map by that room's own grid of names, so the map grows `n` times in each direction. After eight
expansions every name is finally replaced by its mundane diagram. In my input the final map is
`19¹⁰ ≈ 6.1·10¹²` cells wide – far too big to build.

Tiny example (from the statement, no expansion at all): room `T`'s names are a 5 × 5 grid; putting the mundane
diagram of each named room in place gives a 25 × 25 maze of walls and floor. Rooms touch each other only through the
middle doorways, so a walk across it is a chain of rooms: enter the room in the middle-left, cross it from its left
door to its right door (6 steps inside room `T`), step through the doorway into the next room (1 step), and so on.

* **Part 1** – after eight expansions and the final mundane deployment, find the fewest up/down/left/right steps from
  any floor cell of the leftmost column to any floor cell of the rightmost column. The 25 × 25 example map needs 40
  steps; the statement's example after eight expansions (a 9 765 625 × 9 765 625 map) needs 19 472 200.
* **Part 2** – there is no second puzzle on the last day: the second star is awarded ("Deliver The Supplies") once all
  other 23 stars are collected. `Part2` is a stub returning 0 in every language.

## Approach

Call a room deployed with `k` levels of recursion below it a **level-`k` block**: a level-0 block is a mundane
`n × n` room, a level-`k` block is an `n × n` grid of level-`(k−1)` blocks. The full map is the level-9 block of `T`
(the root's own grid counts as one level, plus eight expansions).

The key observation: because `n` is odd, the middle cell of a block's left wall is the middle cell of the left wall
of its middle-left sub-block, and so on down to a mundane doorway. So **every block also has exactly one "door" in the
middle of each side**, and blocks are connected to their neighbours through these doors, just like mundane rooms.
That makes a 4 × 4 matrix of door-to-door distances a complete summary of a block:

1. **Level 0.** For each room type, BFS inside its mundane diagram from each of the four doorway cells; record the
   distance to the other three doorways (∞ if a doorway is cut off – many rooms connect only some of their doors,
   a few connect none).
2. **Level k (repeat 9 times).** For each room type, build a small graph over its `n × n` grid of names: one node
   per (sub-block, side), i.e. `4n² = 1444` nodes. Crossing sub-block `(i, j)` from side `a` to side `b` costs the
   level-`(k−1)` matrix entry of the room named at `(i, j)`; stepping from a door into the facing door of the
   neighbouring sub-block costs 1. Run Dijkstra from each of the block's four middle doors; the distances to the four
   middle doors form the level-`k` matrix of that room type.
3. **Answer.** The level-9 matrix of `T`, entry left door → right door.

**Why it is correct.** A shortest walk between two doors of a block moves between sub-blocks only through shared
door cells, so it splits into pieces that each run inside one sub-block from one of its doors to another. Each piece
can be replaced by the sub-block's own shortest door-to-door walk without making the total longer, so the Dijkstra
over (sub-block, side) nodes finds exactly the shortest walk, and induction over the levels gives the full map.
Two details needed checking on the real data, because a block of level ≥ 2 also has *additional* floor cells on its
outer wall (the middle doors of the smaller blocks along its edge):

* in my input every such extra opening is a dead end – I verified this exactly with a slower program that keeps a
  distance matrix over *all* openings of a block and discards those that lead nowhere: for every room type and every
  level 1–3 only the middle doors survive, and both programs give identical results for 0–3 expansions;
* on the example the method agrees with a plain BFS over the fully expanded map for 0, 1, 2 and 3 expansions (25² up
  to 3125² cells; the Go tests contain this brute force) and reproduces the statement's 19 472 200 for 8 expansions.

Also note that the workshop is built from room `T` (as the statement says), not from the first room in the file.

**Complexity.** `R` room types × 4 sources × 9 levels Dijkstra runs on `4n²` nodes with ≤ 4 edges each:
`O(R · L · n² log n)` = 1 296 runs over 1 444 nodes for my input – about 2·10⁶ heap operations, 36–590 ms
depending on the language. Distances grow by a factor ≈ 30 per level (≈ 8.5·10¹⁴ at the top), so 64-bit integers
are needed; nothing ever depends on the 6·10¹² × 6·10¹² size of the actual map.

### Algorithm

```mermaid
flowchart LR
    IN(["input file"]) --> PARSE["Parse rooms:<br/>name, n×n names grid,<br/>n×n walls grid"]
    PARSE --> P1["Part 1"]
    PARSE --> P2["Part 2:<br/>free star, stub returns 0"]
    subgraph L0 ["Level 0 – mundane rooms"]
        BFS["BFS from each middle doorway<br/>inside the wall diagram"] --> M0["4×4 door matrix<br/>per room type (∞ = cut off)"]
    end
    subgraph LK ["Level k = 1..9 – one block = n×n sub-blocks"]
        GRAPH["nodes: (sub-block i,j, side)<br/>4·n² per room type"] --> EDGES["edges: cross sub-block a→b<br/>= level k−1 matrix of its room<br/>step through doorway = 1"]
        EDGES --> DIJ["Dijkstra from each of the<br/>block's 4 middle doors"]
        DIJ --> MK["level-k 4×4 matrix<br/>per room type"]
    end
    P1 --> BFS
    M0 --> GRAPH
    MK -->|"next level"| GRAPH
    MK -->|"after 1 + 8 levels"| ANS["root T: left door → right door"]
    ANS --> OUT1(["part 1 answer"])
    P2 --> OUT2(["part 2 = 0"])
```

### Worked example

Level-0 door matrices of the example's mundane rooms (order top, bottom, left, right; – = not connected):

| room | T–B | T–L | T–R | B–L | B–R | L–R |
|---|---:|---:|---:|---:|---:|---:|
| `T` | 6 | 8 | 4 | 4 | 4 | 6 |
| `t` | – | – | 4 | 4 | – | – |
| `9` | – | – | – | – | – | – |
| `2` | – | 4 | – | – | 4 | – |

Level 1 = the 25 × 25 map (root `T` without expansion). Its middle row of names is `T T t 2 T`. Dijkstra from the
left door of the middle-left sub-block finds this chain (each `+1` is a step through a doorway):

| sub-block (row, col) | room | crossed | cost |
|---|---|---|---:|
| (2, 0) | `T` | left → right | 6 |
| (2, 1) | `T` | left → right | 1 + 6 |
| (2, 2) | `t` | left → bottom (`t` has no left–right connection) | 1 + 4 |
| (3, 2) | `t` | top → right | 1 + 4 |
| (3, 3) | `2` | left → top | 1 + 4 |
| (2, 3) | `2` | bottom → right | 1 + 4 |
| (2, 4) | `T` | left → right | 1 + 6 |

Total 6 + 7 + 5 + 5 + 5 + 5 + 7 = **40**, the path drawn in the statement. Repeating the level step gives
222, 1 168, 6 006, 30 520, … and 19 472 200 after eight expansions.

## Implementation notes per language

The same algorithm everywhere: parse each `Room "X":` block into a names grid and a walls grid (the first half of
its non-empty lines and the second half), BFS for level 0, then nine rounds of "Dijkstra from 4 doors for every room
type" with a binary-heap priority queue and lazy deletion (stale heap entries are skipped). Nodes are numbered
`(i·n + j)·4 + side`; unreachable doors are a large sentinel (`Inf`) or `Nothing`.

| | C# (.NET 10) – AOT and JIT | C++23 | Go |
|---|---|---|---|
| Parse | `string.Split`, `record Room(string[] Names, string[] Walls)`, list slicing `grid[..half]` | `views::split`, `std::map<char, Room>` | `strings.Split`, `map[byte]Room` |
| Level 0 | `Queue<(int, int)>` BFS over a `long[,]` | `std::deque` BFS | slice-as-queue BFS |
| Levels 1–9 | `PriorityQueue<(int I, int J, Side S), long>`, `enum Side`, tuple deconstruction, local `Relax` function | `std::priority_queue` with `std::greater<>`, `std::array` matrices | `container/heap` with a small `pq` type |
| Part 2 | stub 0 | stub 0 | stub 0 |
| Tests | `--self-test` in the C# binary | `--self-test` in the binary | `go test` (+ brute-force BFS cross-check) |

C# (AOT) vs C# (JIT): same sources; AOT is a self-contained Native AOT executable, JIT is the ordinary
framework-dependent Release build. In process they are almost equal (≈ 54.3 ms AOT vs ≈ 52.3 ms JIT after the
600 ms warm-up – dynamic PGO gives the JIT a small edge on the Dijkstra loop). The whole process shows the real
difference: ≈ 60 ms and 9.3 MB for AOT versus ≈ 198 ms and 37.2 MB for JIT, which has to start the runtime and
compile the code first.

| | Rust | Python | Haskell |
|---|---|---|---|
| Parse | `lines` + `strip_prefix`, `HashMap<u8, Room>` with byte grids | `splitlines`, frozen `dataclass Room` | `lines`, `Data.Array` grids in a strict `Room` record |
| Level 0 | `VecDeque` BFS | `collections.deque` BFS with a dict of distances | queue as two lists, `Data.Map` of distances |
| Levels 1–9 | `BinaryHeap<Reverse<(i64, usize)>>`, `enum Side` with `match`, iterator chain for the neighbours | `heapq` with tuple nodes and a dict of best distances | `Data.Set` as priority queue, `Data.IntMap` of best distances, matrices as `Array (Side, Side) (Maybe Int)` |
| Part 2 | stub 0 | stub 0 | stub 0 |
| Tests | `cargo test` | `unittest` (`test_solution.py`) | `--self-test` in the binary |

Differences between the languages: the work is ~2·10⁶ heap pushes/pops plus map lookups by room name, so the
results mostly measure priority queues and allocation. Rust is fastest (≈ 36 ms in process): flat `Vec` of
distances reused between runs and a tight `BinaryHeap`. C++ follows (≈ 43 ms; same structure, with a `std::map<char, Matrix>` lookup
per node), then both C# builds (≈ 52–54 ms), Go (≈ 73 ms, `container/heap` goes through an interface and
boxes every item), Haskell (≈ 250 ms, persistent `Set`/`IntMap` instead of a mutable heap) and Python (≈ 591 ms,
interpreted loop with tuple keys in a dict). Parse is small everywhere (55–180 µs) except Haskell (≈ 1.7 ms, `String`
lines into arrays). Memory is tiny for the algorithm itself (a few 1 444-entry arrays), so peak RSS is the runtime:
Rust 2.3 MB and C++ 3.7 MB are leanest, Haskell's RTS (63.8 MB) the largest.

Tests in every language: the example's mundane `T` room (left→right = 6), the 25 × 25 map (40), 1/2/3 expansions
(222, 1 168, 6 006 – confirmed by the Go brute-force BFS over the expanded maps) and the full example
(19 472 200).

## Results

| Part | Result |
|---|---|
| 1 | accepted (answer not published) |
| 2 | accepted – free star for having all other stars ("Deliver The Supplies"); stub returns 0 |

All implementations (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell) produce identical answers on the real input
(answers are not published because the input is private).

Benchmark summary: Rust is the fastest overall (≈ 36.3 ms in process) and the leanest (2.3 MB); Python is the slowest
(≈ 591 ms) and Haskell uses the most memory (63.8 MB). Part 2 is a stub, so its "times" (0.05–1.5 µs) only measure
the call overhead – so the part 2 speed component awards no points (see `NO_PART2_DAYS` in `scripts/scoring.py`). The in-process medians use 1000 iterations except Rust
(272), Python (17) and Haskell (40), whose harnesses stop after 10 s. Points (generated below): Speed is weighted –
part 1 best +0.25 / worst −0.25, part 2 best +0.25 / worst −0.25, total parse + part 1 + part 2 best +0.5 / worst
−0.5; Memory (peak RSS) best +1 / worst −1; ties on the displayed value share the points.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-12T06:44:51+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.115+.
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
| C# (AOT) | 93.01 | 54288.3 | 0.053 | 54381.4 | 59.86 ± 2.88 | 58.24 | 9.3 |
| C# (JIT) | 72.94 | 52255.8 | 0.196 | 52329.0 | 197.66 ± 3.72 | 193.19 | 37.2 |
| C++ | 80.64 | 43078.3 | 0.056 | 43159.0 | 44.72 ± 1.01 | 44.12 | 3.7 |
| Go | 55.54 | 73117.5 | 0.108 | 73173.1 | 76.96 ± 0.92 | 74.55 | 7.3 |
| Rust | 90.29 | 36225.5 | 0.073 | 36315.8 | 36.83 ± 0.69 | 36.15 | 2.3 |
| Python | 178.4 | 591205.3 | 1.45 | 591385.2 | 627.38 ± 8.00 | 615.65 | 12.2 |
| Haskell | 1680.5 | 248817.6 | 0.432 | 250498.5 | 285.64 ± 8.04 | 278.57 | 63.8 |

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
    title "Day 12: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 54.4", "C# (JIT) 52.3", "C++ 43.2", "Go 73.2", "Rust 36.3", "Python 591.4", "Haskell 250.5"]
    y-axis "time, ms" 0 --> 700
    bar [54.4, 52.3, 43.2, 73.2, -700, -700, 250.5]
    bar [-700, -700, -700, -700, 36.3, -700, -700]
    bar [-700, -700, -700, -700, -700, 591.4, -700]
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
    title "Day 12: parse, in-process median (ms)"
    x-axis ["C# (AOT) 0.093", "C# (JIT) 0.073", "C++ 0.081", "Go 0.056", "Rust 0.09", "Python 0.18", "Haskell 1.68"]
    y-axis "time, ms" 0 --> 2
    bar [0.093, 0.073, 0.081, -2, 0.09, 0.18, -2]
    bar [-2, -2, -2, 0.056, -2, -2, -2]
    bar [-2, -2, -2, -2, -2, -2, 1.68]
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
    title "Day 12: part 1, in-process median (ms)"
    x-axis ["C# (AOT) 54.3", "C# (JIT) 52.3", "C++ 43.1", "Go 73.1", "Rust 36.2", "Python 591.2", "Haskell 248.8"]
    y-axis "time, ms" 0 --> 700
    bar [54.3, 52.3, 43.1, 73.1, -700, -700, 248.8]
    bar [-700, -700, -700, -700, 36.2, -700, -700]
    bar [-700, -700, -700, -700, -700, 591.2, -700]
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
    title "Day 12: part 2, in-process median (µs)"
    x-axis ["C# (AOT) 0.053", "C# (JIT) 0.2", "C++ 0.056", "Go 0.11", "Rust 0.073", "Python 1.45", "Haskell 0.43"]
    y-axis "time, µs" 0 --> 2
    bar [-2, 0.2, 0.056, 0.11, 0.073, -2, 0.43]
    bar [0.053, -2, -2, -2, -2, -2, -2]
    bar [-2, -2, -2, -2, -2, 1.45, -2]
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
    title "Day 12: whole process, mean (ms)"
    x-axis ["C# (AOT) 59.9", "C# (JIT) 197.7", "C++ 44.7", "Go 77", "Rust 36.8", "Python 627.4", "Haskell 285.6"]
    y-axis "time, ms" 0 --> 800
    bar [59.9, 197.7, 44.7, 77.0, -800, -800, 285.6]
    bar [-800, -800, -800, -800, 36.8, -800, -800]
    bar [-800, -800, -800, -800, -800, 627.4, -800]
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
    title "Day 12: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 9.3", "C# (JIT) 37.2", "C++ 3.7", "Go 7.3", "Rust 2.3", "Python 12.2", "Haskell 63.8"]
    y-axis "peak RSS, MB" 0 --> 80
    bar [9.3, 37.2, 3.7, 7.3, -80, 12.2, -80]
    bar [-80, -80, -80, -80, 2.3, -80, -80]
    bar [-80, -80, -80, -80, -80, -80, 63.8]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. This day has no real part 2 (stub), so the part 2 speed component awards no points. The chart colours of the speed chart follow the total. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 54381.4 | 0 | 0 | 0 | **0** | 9.3 | **0** | **0** |
| C# (JIT) | 52329.0 | 0 | 0 | 0 | **0** | 37.2 | **0** | **0** |
| C++ | 43159.0 | 0 | 0 | 0 | **0** | 3.7 | **0** | **0** |
| Go | 73173.1 | 0 | 0 | 0 | **0** | 7.3 | **0** | **0** |
| Rust | 36315.8 | +0.25 | 0 | +0.5 | **+0.75** | 2.3 | **+1** | **+1.75** |
| Python | 591385.2 | −0.25 | 0 | −0.5 | **−0.75** | 12.2 | **0** | **−0.75** |
| Haskell | 250498.5 | 0 | 0 | 0 | **0** | 63.8 | **−1** | **−1** |

<!-- BENCH:END -->
