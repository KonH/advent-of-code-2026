# Day 10: Icy Expanse

[Puzzle page](https://adventofcode.com/2026/day/10) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

The input is a list of **regions** separated by blank lines (5 regions in my input, each about 9 × 33 tiles). A region
is a small labyrinth drawn with `#` (crystal – a wall robots may never enter), `.` (free path), `@` (a robot, standing
on a path tile) and `S` (a shelter). Robots and shelters are the only things that matter: every robot has to end up on
a shelter, two robots never share a tile, and a robot moves one tile up, down, left or right per instruction (a move
into a wall does nothing).

* **Part 1 – individual instructions.** Each instruction goes to *one* robot. For every region find the fewest
  instructions that put every robot on its own shelter; multiply the per-region minimums.
  Tiny example: one robot at distance 8 from the nearest shelter and another at distance 8 from another one cost
  8 + 8 = 16 instructions. In the statement's first region (3 robots, 3 shelters) the answer is 28.
* **Part 2 – broadcast mode.** Every instruction goes to *all* robots of the region at once; each robot that can move
  in that direction does, the others stay put (and a robot standing on a shelter leaves it if the instruction moves
  it). Find the shortest instruction sequence after which every robot stands on a shelter at the same moment; again
  multiply the per-region minimums. The first statement region needs 21 broadcasts instead of 28 separate moves,
  the second 16 and the third 34.

## Approach

**Part 1.** With individual instructions the robots do not interact (the "no shared tile" rule only matters at the
end), so a robot's cost to reach a shelter is simply the length of its shortest path.

1. Run a BFS from every robot over the free tiles (walls excluded) – the distance to every shelter.
2. This gives a cost matrix *robots × shelters* (unreachable = ∞).
3. Choose a different shelter for every robot with minimal total cost: a bitmask DP over *used shelters*. State
   `mask` = set of shelters already taken; robot number `popcount(mask)` takes one of the free shelters, so
   `best[mask | bit j] = min(best[mask] + cost[i][j])`. The answer is the cheapest mask with `robots` bits set.
4. Multiply the region costs.

Why it works: moving one robot never blocks or helps another (only the final placement must be distinct), so the
problem is exactly "sum of shortest paths + the cheapest one-to-one matching". Complexity per region:
`R · O(tiles)` for the BFS runs plus `O(2^S · S)` for the DP (S ≤ 12 shelters → at most ~50 k steps).

**Part 2.** All robots obey the same instruction, so the state of the region is the tuple of positions of all robots
and one instruction moves every position through its own deterministic transition table (`moves[tile][direction]`,
a wall = stay).

1. Split the region into one small maze per robot (each robot sits alone in its own connected component, up to ~1150
   tiles; a shelter belongs to the maze it is connected to).
2. A joint state is `(pos_1 … pos_R)`; every instruction (U/D/L/R) gives exactly one successor. The goal is: each
   robot's position is a shelter of its own maze.
3. Plain BFS over the joint state is hopeless for 12 robots (the product of ~1000-tile mazes), so use **A\***.
4. The heuristic: for every *pair* of robots precompute, by a reverse BFS over the pair's product state space
   (`tiles_a × tiles_b`, started from all goal pairs and walking the transitions backwards), the exact number of
   broadcasts needed to bring just those two robots into shelters. The heuristic of a joint state is the **maximum**
   over all pairs. It never overestimates (the full solution also solves each pair), so A\* with a binary heap and a
   `best[state]` map returns the true minimum.
5. Multiply the region costs.

Why it works: the broadcast problem is a shortest-path problem on a deterministic automaton, A\* is exact with an
admissible heuristic, and the pairwise tables are a strong lower bound (the interplay of the two most "incompatible"
robots usually dominates). Complexity: pair tables `O(R² · tiles²)` memory/time, and A\* is exponential in the worst
case but visits only a tiny part of the joint space thanks to the heuristic. Part 2 dominates the runtime
everywhere (≥ 98 % of the in-process time), and most of it is spent in the 12-robot region.

### Algorithm

```mermaid
flowchart LR
    IN(["input file"]) --> PARSE["Parse regions:<br/>grid, robots @, shelters S"]
    PARSE --> P1["Part 1"]
    PARSE --> P2["Part 2"]
    subgraph PART1 ["Part 1 – one robot per instruction"]
        BFS["BFS from every robot<br/>to every shelter"] --> COST["cost matrix<br/>robots × shelters"]
        COST --> DP["bitmask DP over used shelters<br/>cheapest one-to-one matching"]
        DP --> PROD1["multiply region costs"]
    end
    subgraph PART2 ["Part 2 – broadcast mode"]
        SPLIT["one maze per robot<br/>moves table tile × direction"] --> PAIR["reverse BFS on every robot pair:<br/>exact pair distance table"]
        PAIR --> ASTAR["A* over joint positions,<br/>h = max over pairs"]
        ASTAR --> PROD2["multiply region costs"]
    end
    P1 --> BFS
    P2 --> SPLIT
    PROD1 --> OUT1(["part 1 answer"])
    PROD2 --> OUT2(["part 2 answer"])
```

### Worked example

Part 1, a corridor `#@..S#` plus a second corridor `#@.S#` in one region: the BFS distances are 3 and 2, there is one
shelter per robot, so the cost matrix is diagonal (off-diagonal = ∞) and the DP gives 3 + 2 = 5.

Part 2, two robots in separate mazes `#@.S#` and `#@..S#`: the instruction `R` moves both right. After two `R`
the first robot stands on its shelter, the second one needs one more `R`, and the first robot is then blocked by
the wall and stays on its shelter – so `RRR` puts both on shelters in 3 broadcasts. Individually they would need
2 + 3 = 5 instructions. Broadcasting is cheaper whenever the robots can share moves, and more expensive when walls
make them need conflicting moves.

## Implementation notes per language

The same algorithm everywhere: BFS + subset DP for part 1; per-robot move tables, pairwise reverse-BFS tables and A\*
with a binary heap and a hash map of best costs for part 2.

| | C# (.NET 10) – AOT and JIT | C++23 | Go |
|---|---|---|---|
| Parse | `string.Split` into `record Region`, LINQ to find `@` / `S` | `std::views::split` over a `string_view`, `struct Region` of vectors | `strings.Split`, `Region` struct |
| Part 1 | `Queue<(int,int)>` BFS, `double`/`int` DP array, `BitOperations.PopCount` | `std::deque` BFS, `std::popcount`, `std::vector` DP | slice BFS, `bits.OnesCount` |
| Part 2 | `PriorityQueue<(string State, int G), int>`, `Dictionary<string,int>` keyed by a packed string | `std::priority_queue` + `std::unordered_map<std::vector<uint16_t>, int, StateHash>` | `container/heap` + `map[string]int` with a packed key |
| Tests | `--self-test` in the C# binary | `--self-test` in the binary | `go test` |

C# (AOT) vs C# (JIT): same sources; AOT is a self-contained Native AOT executable, JIT is the ordinary
framework-dependent Release build. In process they are practically equal (≈ 69.1 ms vs 69.5 ms for parse + both
parts): the hot code (heap operations and hash lookups) is JIT-compiled to optimised code during the 600 ms warm-up,
and AOT compiles the same IL with the same back end. The whole-process numbers differ a lot: ≈ 80 ms and 16.9 MB for
AOT versus ≈ 161 ms and 47.2 MB for JIT, which has to load the runtime and JIT-compile everything on start-up.

| | Rust | Python | Haskell |
|---|---|---|---|
| Parse | `str::split("\n\n")` + `lines`, `struct Region` | `split("\n\n")`, frozen `dataclass` | `lines` + list comprehensions, `Region` ADT |
| Part 1 | `VecDeque` BFS, `count_ones` | `deque` BFS, `int.bit_count` | `Data.Sequence` queue + `Data.Map` distances, `popCount` |
| Part 2 | `BinaryHeap<Reverse<…>>` + `HashMap<Vec<u16>, u32>`, borrowed tables | `heapq` + `dict` keyed by position tuples | `Data.Set` as priority queue + `Data.Map`, unboxed arrays for the move tables |
| Tests | `cargo test` | `unittest` (`test_solution.py`) | `--self-test` in the binary |

Differences between the languages: the algorithm and the data (vectors of `u16` positions as hash keys) are the same,
so the result is decided by the quality of the heap/hash-map code and by the allocator. Rust (45.9 ms) and C++
(51.1 ms) are close and both use compact `Vec<u16>` position keys (C++ with a cheap multiplicative hash).
C# AOT is ≈ 50 % slower than Rust, Go ≈ 70 % slower (`container/heap` goes through an interface, string keys have to
be packed and hashed). Haskell is ≈ 7× slower than Rust (persistent `Data.Set`/`Data.Map` for the open list and best costs instead of a mutable heap and hash table,
lots of allocation), Python ≈ 20× (tuple hashing and `heapq` in interpreted code). Parse is a visible cost only in
C# (≈ 0.9 ms against 13–35 µs in C++/Go/Rust – LINQ and records allocate far more than index loops), but part 2
dominates everything anyway. Memory: the pair tables and the state maps are large, so C# JIT (runtime + JIT) and Python both reach
47.2 MB (tied worst), Go 46.3 MB, while Rust (7.9 MB) and C++ (9.0 MB) stay small.

## Results

| Part | Result |
|---|---|
| 1 | accepted (answer not published) |
| 2 | accepted (answer not published) |

All implementations (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell) produce identical answers on the real input
(answers are not published because the input is private).

Benchmark summary: Rust is the fastest overall (45.9 ms in process) and the leanest (7.9 MB); Python is the slowest
(916 ms). Points (generated below): Speed is weighted – part 1 best +0.25 / worst −0.25, part 2 best +0.25 / worst
−0.25, total parse + part 1 + part 2 best +0.5 / worst −0.5; Memory (peak RSS) best +1 / worst −1; ties on the
displayed value share the points.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-10T06:54:41+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.18.66+.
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
| C# (AOT) | 956.8 | 126.0 | 67989.0 | 69071.8 | 80.83 ± 5.14 | 76.47 | 16.9 |
| C# (JIT) | 876.2 | 126.4 | 68481.1 | 69483.7 | 162.42 ± 4.93 | 156.56 | 47.2 |
| C++ | 12.89 | 95.68 | 50982.6 | 51091.1 | 56.46 ± 4.55 | 53.19 | 9.0 |
| Go | 34.50 | 288.0 | 77813.2 | 78135.6 | 85.59 ± 3.20 | 76.86 | 46.3 |
| Rust | 15.61 | 88.24 | 45781.3 | 45885.1 | 54.03 ± 3.67 | 48.24 | 7.9 |
| Python | 641.2 | 2771.9 | 912788.8 | 916201.9 | 953.49 ± 47.48 | 902.97 | 47.2 |
| Haskell | 466.7 | 1579.0 | 320438.6 | 322484.3 | 331.51 ± 12.99 | 313.49 | 22.7 |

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
    title "Day 10: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 69.1", "C# (JIT) 69.5", "C++ 51.1", "Go 78.1", "Rust 45.9", "Python 916.2", "Haskell 322.5"]
    y-axis "time, ms" 0 --> 2000
    bar [69.1, 69.5, 51.1, 78.1, -2000, -2000, 322.5]
    bar [-2000, -2000, -2000, -2000, 45.9, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 916.2, -2000]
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
    title "Day 10: parse, in-process median (µs)"
    x-axis ["C# (AOT) 956.8", "C# (JIT) 876.2", "C++ 12.9", "Go 34.5", "Rust 15.6", "Python 641.2", "Haskell 466.7"]
    y-axis "time, µs" 0 --> 2000
    bar [-2000, 876.2, -2000, 34.5, 15.6, 641.2, 466.7]
    bar [-2000, -2000, 12.9, -2000, -2000, -2000, -2000]
    bar [956.8, -2000, -2000, -2000, -2000, -2000, -2000]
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
    title "Day 10: part 1, in-process median (ms)"
    x-axis ["C# (AOT) 0.13", "C# (JIT) 0.13", "C++ 0.096", "Go 0.29", "Rust 0.088", "Python 2.77", "Haskell 1.58"]
    y-axis "time, ms" 0 --> 4
    bar [0.13, 0.13, 0.096, 0.29, -4, -4, 1.58]
    bar [-4, -4, -4, -4, 0.088, -4, -4]
    bar [-4, -4, -4, -4, -4, 2.77, -4]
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
    title "Day 10: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 68", "C# (JIT) 68.5", "C++ 51", "Go 77.8", "Rust 45.8", "Python 912.8", "Haskell 320.4"]
    y-axis "time, ms" 0 --> 2000
    bar [68.0, 68.5, 51.0, 77.8, -2000, -2000, 320.4]
    bar [-2000, -2000, -2000, -2000, 45.8, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 912.8, -2000]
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
    title "Day 10: whole process, mean (ms)"
    x-axis ["C# (AOT) 80.8", "C# (JIT) 162.4", "C++ 56.5", "Go 85.6", "Rust 54", "Python 953.5", "Haskell 331.5"]
    y-axis "time, ms" 0 --> 2000
    bar [80.8, 162.4, 56.5, 85.6, -2000, -2000, 331.5]
    bar [-2000, -2000, -2000, -2000, 54.0, -2000, -2000]
    bar [-2000, -2000, -2000, -2000, -2000, 953.5, -2000]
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
    title "Day 10: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 16.9", "C# (JIT) 47.2", "C++ 9", "Go 46.3", "Rust 7.9", "Python 47.2", "Haskell 22.7"]
    y-axis "peak RSS, MB" 0 --> 60
    bar [16.9, -60, 9.0, 46.3, -60, -60, 22.7]
    bar [-60, -60, -60, -60, 7.9, -60, -60]
    bar [-60, 47.2, -60, -60, -60, 47.2, -60]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 69071.8 | 0 | 0 | 0 | **0** | 16.9 | **0** | **0** |
| C# (JIT) | 69483.7 | 0 | 0 | 0 | **0** | 47.2 | **−0.5** | **−0.5** |
| C++ | 51091.1 | 0 | 0 | 0 | **0** | 9.0 | **0** | **0** |
| Go | 78135.6 | 0 | 0 | 0 | **0** | 46.3 | **0** | **0** |
| Rust | 45885.1 | +0.25 | +0.25 | +0.5 | **+1** | 7.9 | **+1** | **+2** |
| Python | 916201.9 | −0.25 | −0.25 | −0.5 | **−1** | 47.2 | **−0.5** | **−1.5** |
| Haskell | 322484.3 | 0 | 0 | 0 | **0** | 22.7 | **0** | **0** |

<!-- BENCH:END -->
