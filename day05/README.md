# Day 5: Rhythmic Factory

[Puzzle page](https://adventofcode.com/2026/day/5) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

A "fancy microwave" has a numeric screen that starts at `0` and a handful of unusual buttons. The input is just the
list of buttons (my input has 9 of them). Each button transforms the displayed number:

| Button | Effect | Example |
|---|---|---|
| `[A]` | append the digits of `A` (if the screen shows 0, it becomes `A`) | 3 → `[3]` → 33 |
| `[*A]` | multiply by `A` | 123 → `[*11]` → 1353 |
| `[/A]` | integer division by `A`, rounded down | 118 → `[/7]` → 16 |
| `[A->B]` | replace every digit `A` with `B` in the decimal form | 101 → `[1->8]` → 808 |
| `[oct]` | write the number in base 8 and read those digits as a decimal number | 123 → `[oct]` → 173 |
| `[bksp]` | delete the last digit (a single digit becomes 0) | 26 → `[bksp]` → 2 |

A tiny example with only two buttons, `[2]` and `[*3]`:

```
0 presses : 0
1 press   : [2] -> 2            [*3] -> 0 (already known)
2 presses : 2[2] -> 22          2[*3] -> 6
3 presses : 22[2] -> 222  22[*3] -> 66  6[2] -> 62  6[*3] -> 18
distinct values within 3 presses: 0, 2, 6, 18, 22, 62, 66, 222   -> sum 398
```

* **Part 1** – find every distinct number that can be on the screen after **at most three** presses (including 0
  for no press at all) and add them up. In the puzzle's six-button example there are 22 such numbers with sum 4268.
* **Part 2** – now any number of presses is allowed, but the screen has only **four digits**: a press that would
  produce a value above 9999 simply does nothing. Again add up every distinct value that can appear. With the two
  buttons above, `[2]` builds 2, 22, 222, 2222, and `[*3]` multiplies them (6, 66, 666, 6666, …); 2222 `[*3]` → 6666
  is allowed, but 6666 `[*3]` would be 19998, so the press is refused and the screen keeps 6666. In the puzzle's
  six-button example 8 040 distinct values are reachable this way, with sum 35332647.

## Approach

The problem is a **reachability question on a graph**: every possible screen value is a node, and pressing a button
is an edge from the current value to the new one. "Which values can I reach?" is answered by a graph search from 0.

1. **Parse** – pick out every `[...]` token and turn it into a `Button` (kind + operand): `oct`, `bksp`, `*A`, `/A`,
   `A->B` or a plain number `A` (for appends the factor `10^digits(A)` is precomputed, so appending is
   `v * 10^digits + A`).
2. **Part 1 – breadth-first search by layers, depth 3.** Keep a set `seen = {0}` and a *frontier* (values first
   reached in the previous layer), initially `[0]`. Three times: press every button on every frontier value; each
   result not yet in `seen` is added to `seen` and to the next frontier. At the end, sum `seen`.
3. **Part 2 – plain graph search over 10 000 nodes.** Values live in `0..9999`, so `seen` becomes a boolean array of
   10 000 entries. Starting from 0, pop a value from a stack, press every button, and push each result that is
   `≤ 9999` and not yet marked. When the stack is empty, every reachable value is marked; sum their indices.
   A result above 9999 is exactly "the button does nothing", which leads back to the same node and adds nothing.

### Algorithm

```mermaid
flowchart LR
    IN(["input file"]) --> PARSE["<b>Parse</b><br/>every [token] → Button<br/>(append, *, /, A→B, oct, bksp)"]

    PARSE --> P1A["<b>Part 1</b><br/>seen = {0}, frontier = [0]"]
    P1A --> P1B{"fewer than<br/>3 layers?"}
    P1B -- yes --> P1C["next = new values of<br/>Press(b, v) for all<br/>v in frontier, b in buttons"]
    P1C --> P1D["seen += next<br/>frontier = next"]
    P1D --> P1B
    P1B -- no --> P1R(["Part 1 = sum of seen"])

    PARSE --> P2A["<b>Part 2</b><br/>seen[0..9999] = false<br/>seen[0] = true, stack = [0]"]
    P2A --> P2B{"stack<br/>empty?"}
    P2B -- no --> P2C["v = pop()<br/>w = Press(b, v)<br/>for every button b"]
    P2C --> P2D{"w ≤ 9999 and<br/>not seen[w]?"}
    P2D -- yes --> P2E["seen[w] = true<br/>push(w)"]
    P2E --> P2B
    P2D -- "no (press does nothing<br/>or already known)" --> P2B
    P2B -- yes --> P2R(["Part 2 = sum of v<br/>with seen[v]"])

    P1C -.-> PRESS
    P2C -.-> PRESS

    subgraph PRESS ["Press(button, v)"]
        direction TB
        K{"kind"} -- "append A" --> K1["v = 0 ? A : v·10^digits(A) + A"]
        K -- "*A  /  /A" --> K2["v · A  /  ⌊v / A⌋"]
        K -- "A→B" --> K3["decimal string,<br/>replace all A by B, parse"]
        K -- "oct" --> K4["base-8 digits read<br/>as decimal"]
        K -- "bksp" --> K5["⌊v / 10⌋"]
    end
```

### Worked example

Puzzle example buttons `[9] [*9] [/2] [1->9] [oct] [bksp]`, part 1 layers:

| layer | new values (not seen before) | how |
|--:|---|---|
| 0 | 0 | start |
| 1 | 9 | `[9]`; every other button maps 0 to 0 (`[1->9]` has no 1 to replace, `[oct]` of 0 is 0) |
| 2 | 99, 81, 4, 11 | from 9: `[9]`, `[*9]`, `[/2]`, `[oct]` (`[1->9]` gives 9 again, `[bksp]` gives 0) |
| 3 | 999, 891, 49, 143, 819, 729, 40, 89, 121, 8, 36, 2, 5, 119, 13, 1 | all buttons on 99, 81, 4, 11 |

That is 1 + 1 + 4 + 16 = 22 distinct values with sum 4268, as in the statement. Values found again in a later
layer (for example 9 from `9 [1->9]`) are skipped, which is what keeps the search small.

### Why it is correct

* *Part 1*: layer `k` contains exactly the values whose shortest press sequence has length `k` (standard BFS
  argument: every such value is one press away from a value of layer `k−1`). So the union of layers 0..3 is exactly
  "reachable with at most three presses". Skipping a value that is already in `seen` loses nothing: it was reached
  with fewer presses, so everything reachable from it within the remaining presses was (or will be) generated from
  its earlier occurrence, which had at least as many presses left.
* *Part 2*: with the four-digit limit the state space is finite (10 000 values) and the order of presses does not
  matter for *reachability*, so any complete graph search (DFS with a stack, as here, or BFS) marks exactly the
  values connected to 0. A refused press is a self-loop and never creates a new value.
* No value ever becomes negative and all operations stay within 64-bit integers (part 1 numbers have at most a few
  digits; in part 2 every input to a press is ≤ 9999).

### Complexity and why it is fast

* Part 1: at most `b + b² + b³` presses for `b` buttons (≤ 819 for `b = 9`); in practice far fewer, because
  duplicates are pruned – my input reaches only 96 distinct values. A few microseconds.
* Part 2: every one of the at most 10 000 values is expanded once, so `O(10 000 · b)` presses – about 75 000 for
  my input (8 308 reachable values × 9 buttons). Memory is a 10 000-entry array plus the stack. This takes about
  0.6–1.1 ms; the dominant cost is the `[A->B]` buttons, which convert the number to a decimal string, replace and
  parse it back (one or two short heap strings per press). A digit-by-digit numeric replace would be faster, but the
  string version is the natural, readable way to express "replace digits" in all six languages and keeps the
  algorithm identical everywhere.

## Implementation notes per language

| | C# (.NET 10) – AOT and JIT | C++23 | Go |
|---|---|---|---|
| Parse | source-generated `[GeneratedRegex]` + LINQ `Select`; list patterns (`['*', .. var a]`) in a `switch` expression | manual `find('[')`/`find(']')` scan over a `string_view`, `std::from_chars`, designated initializers | `regexp.FindAllStringSubmatch`, `strings.Cut` for `A->B` |
| Button | `readonly record struct Button` + `enum Op`, `Press` is a `switch` expression | `struct Button` + `enum class Op`, `press` is a `switch`; `constexpr` octal helper with `static_assert` | `struct Button` + `iota` constants, `Press` method with `switch` |
| `A->B` | `v.ToString().Replace(From, To)` + `long.Parse` | `std::to_string`, `find`/`replace` loop, `from_chars` | `strconv.FormatInt` + `strings.ReplaceAll` + `strconv.ParseInt` |
| Part 1 | `HashSet<long>` + two swapped `List<long>` frontiers, LINQ `Sum()` | `std::unordered_set<int64_t>` + swapped `std::vector` frontiers, `std::reduce` | `map[int64]struct{}` + reused slices, loop sum |
| Part 2 | `bool[10000]` + `Stack<int>`, `Select((reached, v) => …).Sum()` | `std::vector<bool>` (bit-packed) + `std::vector` as stack | `[]bool` + slice as stack, `for v, ok := range` |
| Tests | `--self-test`: every button example from the statement, part 1 (22 values, 4268) and part 2 (35332647) examples | `--self-test`: same examples | `go test`: same examples + a BFS cross-check of part 2 |

**Language differences.** The algorithm and data structures are the same; the differences are in the hot
`[A->B]` path and in containers. C++ is fastest in part 2: `std::to_string` of a ≤ 4-digit number fits the small
string buffer (no heap allocation) and `from_chars` is a tight loop. C# and Go allocate a new string for the
number and another one for the replaced text on every replace press (and Go's `map` / C#'s `HashSet` hashing costs a
bit in part 1). Go's parse uses the general `regexp` engine, but on a 50-byte input that is only ~3 µs; C++'s hand
scan is 0.4 µs.

**C# (AOT) vs C# (JIT)** use exactly the same sources. AOT is the self-contained Native AOT executable (machine code
produced at build time, no JIT, no runtime to load); JIT is the ordinary framework-dependent Release build whose
methods are compiled at first call and later recompiled by the tiered JIT with dynamic PGO. After the 600 ms warm-up
the JIT build is actually **faster in process** (806 µs vs 943 µs): dynamic PGO devirtualises and inlines the hot
`Press` switch / string path based on the observed button kinds, which static AOT compilation cannot. But as a whole
process the JIT build needs ~48 ms (runtime start-up and JIT compilation) versus 3.3 ms for AOT, and 32 MB of peak
memory versus 4.5 MB.

### Rust, Python and Haskell

**Rust, Python and Haskell** implement exactly the same algorithm. Rust is written with iterators, `enum`/`match` and
the standard collections, without `unsafe` or external crates; Python is plain, readable standard-library code (no
NumPy); Haskell is pure functional code with strict containers, and its benchmark harness forces every result with
`Control.DeepSeq.force` so laziness cannot skip work.

| | Rust | Python | Haskell |
|---|---|---|---|
| Button | `enum Button` with data per variant, `impl FromStr`, `match` in `press` | frozen `@dataclass` with a `kind` field, parsed with `re` | algebraic data type, `press` by pattern matching |
| Text operations (replace, octal) | `to_string().replace(…)`, `format!("{v:o}")` | `str.replace`, `oct()` / `format(v, "o")` | hand-written `replaceAll`, `Numeric.showOct` |
| Part 1 (3 presses) | layered BFS with `HashSet<i64>` and a `Vec` frontier | layered BFS with `set` | layered BFS with `Data.IntSet` (`difference` / `union`) |
| Part 2 (screen 0–9999) | DFS with a `Vec<bool>` of 10 000 flags | DFS with a list of flags | DFS with `Data.IntSet` |
| Tests | `cargo test` | `unittest` | `--self-test` |

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All seven implementations (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell) produce identical answers on the real input (answers are not
published because the input is private).

**Benchmark summary** (details, charts and points below).

* In-process total (parse + part 1 + part 2): C++ 641 µs, C# (JIT) 806 µs, C# (AOT) 943 µs, Rust 1.00 ms, Go 1.21 ms,
  Python 10.8 ms, **Haskell 22.3 ms**. Part 2 (the search over all 10 000 screen values) is practically the whole cost:
  every press of a "replace digits" button formats and re-parses a number. C++ wins because its short strings stay in
  the small-string buffer; Rust and Go allocate a `String` per press. Haskell's `String` (a linked list) makes these
  text operations the most expensive.
* Whole process: C++ 2.0 ms, Rust 2.0 ms, Go 3.2 ms, C# (AOT) 3.3 ms, Haskell 27 ms, Python 42 ms, **C# (JIT) 48 ms**.
* Peak memory: Rust 2.1 MB, Go 2.7 MB, C++ 3.7 MB, C# (AOT) 4.5 MB, Haskell 8.3 MB, Python 12.2 MB, **C# (JIT) 32 MB**.
* Points: speed – C# (JIT) +0.25 (part 1), C++ +0.75 (part 2 + total), Haskell −1; memory – Rust +1, C# (JIT) −1.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-07T08:03:20+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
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
| C# (AOT) | 2.91 | 4.76 | 935.1 | 942.7 | 3.31 ± 0.40 | 2.49 | 4.5 |
| C# (JIT) | 2.81 | 4.14 | 798.7 | 805.6 | 48.09 ± 4.96 | 43.25 | 32.1 |
| C++ | 0.443 | 4.96 | 636.0 | 641.4 | 1.99 ± 2.00 | 1.51 | 3.7 |
| Go | 3.30 | 9.75 | 1196.5 | 1209.6 | 3.16 ± 0.48 | 2.34 | 2.7 |
| Rust | 0.510 | 5.73 | 997.4 | 1003.6 | 1.99 ± 0.26 | 1.54 | 2.1 |
| Python | 11.54 | 34.10 | 10710.0 | 10755.6 | 41.84 ± 5.99 | 36.08 | 12.2 |
| Haskell | 8.66 | 49.24 | 22193.6 | 22251.5 | 26.87 ± 4.03 | 22.93 | 8.3 |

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
    title "Day 5: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 0.94", "C# (JIT) 0.81", "C++ 0.64", "Go 1.21", "Rust 1", "Python 10.8", "Haskell 22.3"]
    y-axis "time, ms" 0 --> 30
    bar [0.94, 0.81, -30, 1.21, 1.0, 10.8, -30]
    bar [-30, -30, 0.64, -30, -30, -30, -30]
    bar [-30, -30, -30, -30, -30, -30, 22.3]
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
    title "Day 5: parse, in-process median (µs)"
    x-axis ["C# (AOT) 2.91", "C# (JIT) 2.81", "C++ 0.44", "Go 3.3", "Rust 0.51", "Python 11.5", "Haskell 8.67"]
    y-axis "time, µs" 0 --> 20
    bar [2.91, 2.81, -20, 3.3, 0.51, -20, 8.67]
    bar [-20, -20, 0.44, -20, -20, -20, -20]
    bar [-20, -20, -20, -20, -20, 11.5, -20]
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
    title "Day 5: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 4.76", "C# (JIT) 4.14", "C++ 4.96", "Go 9.75", "Rust 5.73", "Python 34.1", "Haskell 49.2"]
    y-axis "time, µs" 0 --> 60
    bar [4.76, -60, 4.96, 9.75, 5.73, 34.1, -60]
    bar [-60, 4.14, -60, -60, -60, -60, -60]
    bar [-60, -60, -60, -60, -60, -60, 49.2]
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
    title "Day 5: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 0.94", "C# (JIT) 0.8", "C++ 0.64", "Go 1.2", "Rust 1", "Python 10.7", "Haskell 22.2"]
    y-axis "time, ms" 0 --> 30
    bar [0.94, 0.8, -30, 1.2, 1.0, 10.7, -30]
    bar [-30, -30, 0.64, -30, -30, -30, -30]
    bar [-30, -30, -30, -30, -30, -30, 22.2]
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
    title "Day 5: whole process, mean (ms)"
    x-axis ["C# (AOT) 3.31", "C# (JIT) 48.1", "C++ 1.99", "Go 3.16", "Rust 1.99", "Python 41.8", "Haskell 26.9"]
    y-axis "time, ms" 0 --> 60
    bar [3.31, -60, -60, 3.16, -60, 41.8, 26.9]
    bar [-60, -60, 1.99, -60, 1.99, -60, -60]
    bar [-60, 48.1, -60, -60, -60, -60, -60]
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
    title "Day 5: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 4.5", "C# (JIT) 32.1", "C++ 3.7", "Go 2.7", "Rust 2.1", "Python 12.2", "Haskell 8.3"]
    y-axis "peak RSS, MB" 0 --> 40
    bar [4.5, -40, 3.7, 2.7, -40, 12.2, 8.3]
    bar [-40, -40, -40, -40, 2.1, -40, -40]
    bar [-40, 32.1, -40, -40, -40, -40, -40]
```

### Points

Two separate categories, decided only among the seven main implementations (C# AOT, C# JIT, C++, Go, Rust, Python,
Haskell). **Speed** is weighted (in-process medians): best part 1 +0.25 / worst −0.25, best part 2 +0.25 / worst −0.25,
best total parse + part 1 + part 2 +0.5 / worst −0.5. **Memory** (peak RSS of the whole process): best 🟩 +1,
worst 🟥 −1. Everybody else gets 0; ties are judged on the displayed value (times to 3 significant digits, memory to
0.1 MB) and tied winners/losers share the weight equally. The chart colours of the speed chart follow the total. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Total (parse+P1+P2), µs | Part 1 pts (±0.25) | Part 2 pts (±0.25) | Total pts (±0.5) | **Speed pts** | Peak RSS, MB | **Memory pts** (±1) | **Day total** |
|---|---:|:---:|:---:|:---:|:---:|---:|:---:|:---:|
| C# (AOT) | 942.7 | 0 | 0 | 0 | **0** | 4.5 | **0** | **0** |
| C# (JIT) | 805.6 | +0.25 | 0 | 0 | **+0.25** | 32.1 | **−1** | **−0.75** |
| C++ | 641.4 | 0 | +0.25 | +0.5 | **+0.75** | 3.7 | **0** | **+0.75** |
| Go | 1209.6 | 0 | 0 | 0 | **0** | 2.7 | **0** | **0** |
| Rust | 1003.6 | 0 | 0 | 0 | **0** | 2.1 | **+1** | **+1** |
| Python | 10755.6 | 0 | 0 | 0 | **0** | 12.2 | **0** | **0** |
| Haskell | 22251.5 | −0.25 | −0.25 | −0.5 | **−1** | 8.3 | **0** | **−1** |

<!-- BENCH:END -->
