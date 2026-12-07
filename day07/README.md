# Day 7: Lava Flows

[Puzzle page](https://adventofcode.com/2026/day/7) · Status: ⭐⭐ both parts accepted

## Problem (in my own words)

The input is a long, shuffled list of **location descriptions** on a 2D plane. Every location has a name made of
capital letters, and each line describes one location in one of three ways:

* `A is at 10,20` – absolute coordinates;
* `B is +3,-5 from A` – an **offset** from another location (B = A + (3, −5));
* `C is between A and B` – the **exact midpoint** of two other locations (C = (A + B) / 2).

The catch: many lines are useless or misleading on their own. A line may refer to a name that is never described
anywhere, the same location may be described several times in different ways (189 of the 617 described names in my
input have two or three descriptions), and the lines are in random order. My input has 812 lines and 915 distinct
names (298 names are only ever mentioned, never described).

A tiny example (from the statement):

```
A is at 10606,13707          B = A + (17, −161)                 = 10623,13546
B is +17,-161 from A         D = midpoint(E, B)                 = 10501,13717
C is -91,+60 from D          C = D + (−91, +60)                 = 10410,13777
E is at 10379,13888          SHOVEL = midpoint(F, C)            = 10185,13797
G is +0,-0 from H            (G can never be placed: H is not described anywhere)
SHOVEL is between F and C
F is at 9960,13817
D is between E and B
```

* **Part 1** – find the coordinates of the location called `SHOVEL` (answer is text, `x,y`). It can be computed
  "forwards": start from the absolute locations and keep applying descriptions whose inputs are already known.
* **Part 2** – find the coordinates of the location called `X`. In the real input `X` **cannot** be reached forwards:
  it is described only as an offset from a name that is never described, and its neighbours are no better. But the
  descriptions still pin it down if you read them *in every direction at once* – for example, if `M` is known and
  `M is between P and Q` and `P is +2,+0 from Q`, then P and Q are both determined, although neither can be
  computed from a known location directly. In other words, part 2 asks to solve the whole set of descriptions as a
  **system of linear equations**.

## Approach

### Part 1 – forward resolution in dependency order (a worklist)

1. **Parse** every line into a rule `target, kind, (x, y), a, b`; names get dense integer ids in first-seen order
   (a hash map name → id), so all later work is on arrays.
2. For every rule count how many **distinct locations it still needs** (`at` – 0, offset – 1, between – 1 or 2), and
   register the rule in the "waiting list" of each of those locations.
3. Put all rules that need nothing (`at` rules) into a queue.
4. Pop a rule. If its target is already known (another description got there first) skip it; otherwise compute the
   target (copy / add offset / midpoint), and for every rule waiting for that target decrement its counter – a rule
   whose counter reaches 0 goes into the queue.
5. When the queue is empty, every location that can be derived forwards is known. Part 1 prints `SHOVEL`.

This is Kahn's topological sort generalised to "any one description is enough" (an OR of ANDs): a location becomes
known as soon as **one** of its rules has **all** of its inputs. Names that are never described, and cycles of
descriptions, simply never fire – no recursion, no cycle detection needed. On my input this places 240 of the 915
names, including `SHOVEL`.

### Part 2 – the whole input as a linear system (exact Gauss–Jordan elimination)

Every rule is a linear equation over the unknown positions (x and y are independent but have the same coefficients,
so each equation simply carries two right-hand sides):

| rule | equation |
|---|---|
| `T is at x,y` | `T = (x, y)` |
| `T is dx,dy from A` | `T − A = (dx, dy)` |
| `T is between A and B` | `2T − A − B = (0, 0)` |

1. Keep a set of **pivot rows**, each owning one "pivot" location, always fully reduced (no pivot location appears in
   any other row). Rows are sparse maps location → coefficient; coefficients and right-hand sides are **exact
   fractions** (`num/den` in 64-bit integers, kept in lowest terms) – midpoints produce halves.
2. For each rule in input order: build its equation, subtract the existing pivot rows to remove every pivot location
   from it.
   * Nothing left and right-hand side 0 → the rule is implied by earlier ones (redundant); non-zero would be a
     contradiction (never happens).
   * Otherwise choose the smallest remaining location id as the new pivot, divide the row by its coefficient, and
     eliminate that location from all older rows.
3. At the end, a row that has a **single** coefficient reads `1·L = (x, y)`: location `L` is uniquely determined.
   Rows with more terms tie several unknowns together and determine none of them. Part 2 prints the row of `X`
   (and checks that the coordinates are whole numbers).

On my input all 812 equations are independent (812 pivots over 915 unknowns), and the reduced system determines
**618** locations – 378 more than forward resolution, `X` among them.

### Why it works

* *Part 1*: a rule fires exactly when all its inputs are known, so every computed position follows from absolute
  positions by the rules; conversely, any location that is reachable by some chain of rules gets computed, because
  the chain's rules fire in order (induction over the chain). All descriptions of the same location are
  consistent in the puzzle input (I verified this with an exact solver), so taking the first one that fires is
  enough.
* *Part 2*: Gauss–Jordan elimination performs only reversible row operations, so the reduced system has exactly the
  same solutions as the input. In reduced form every non-pivot location is a free parameter; a pivot location whose
  row contains no free parameter has the same value in every solution – it is determined – and one whose row does
  contain a free parameter can take infinitely many values. So "single coefficient in its row" is exactly
  "uniquely determined by the input". Exact fractions remove any rounding doubt. Part 2 is a strict
  generalisation of part 1: the solver also finds `SHOVEL` and everything else the forward pass finds (the tests check
  this on the example).

### Complexity and why it is fast enough

`R` rules (812), `N` names (915).

* Parse: linear in the input size (one split per line and a hash lookup per name), ≈ 220 µs.
* Part 1: every rule enters the queue at most once and every waiting-list entry is touched once: `O(R + N)`,
  ≈ 35–55 µs.
* Part 2: in general Gauss–Jordan is `O(R²·N)`, but these equations have 1–3 terms and stay very sparse while being
  reduced (at most 10 terms per row on my input, numerators/denominators below 2²³). The dominant cost is that every
  new pivot is looked up in all older rows (`R²/2` ≈ 330 000 hash lookups) plus the hash-map row updates – about
  4–6 ms. Dense elimination with doubles would be faster on this size, but sparse exact rows keep the code simple
  and provably exact.

### Algorithm

```mermaid
flowchart LR
    IN(["input file"]) --> PARSE["<b>Parse</b><br/>name → dense id<br/>rule = target, kind,<br/>(x, y), a, b"]
    PARSE --> P1A
    PARSE --> P2A

    subgraph P1 ["Part 1: forward worklist"]
        direction TB
        P1A["pending[rule] = distinct inputs<br/>waiting[loc] += rule"] --> P1B["queue ← rules with<br/>pending = 0 (at)"]
        P1B --> P1C{"queue empty?"}
        P1C -- no --> P1D["pop rule; target unknown?<br/>→ compute it (at / +offset / midpoint)"]
        P1D --> P1E["for rules waiting on target:<br/>pending−−, push at 0"]
        P1E --> P1C
        P1C -- yes --> P1R(["Part 1 = pos[SHOVEL]"])
    end

    subgraph P2 ["Part 2: exact Gauss–Jordan"]
        direction TB
        P2A["next rule → equation<br/>T=(x,y) · T−A=d · 2T−A−B=0"] --> P2B["subtract existing pivot rows<br/>(remove pivot locations)"]
        P2B --> P2C{"row empty?"}
        P2C -- "yes: redundant" --> P2A
        P2C -- no --> P2D["pivot = smallest location;<br/>normalise; eliminate it<br/>from all older rows"]
        P2D --> P2E{"more rules?"}
        P2E -- yes --> P2A
        P2E -- no --> P2R(["Part 2 = row of X<br/>(only if it has a single term)"])
    end
```

### Worked example

**Part 1** on the example above (rules numbered in input order, r0 = `A is at …` … r7 = `D is between E and B`):

| step | queue before | pop | result | counters that drop |
|--:|---|---|---|---|
| 0 | r0 (A), r3 (E), r6 (F) | – | – | – |
| 1 | r0 r3 r6 | r0 | A = 10606,13707 | r1 (B from A): 1 → 0, queued |
| 2 | r3 r6 r1 | r3 | E = 10379,13888 | r7 (D between E, B): 2 → 1 |
| 3 | r6 r1 | r6 | F = 9960,13817 | r5 (SHOVEL between F, C): 2 → 1 |
| 4 | r1 | r1 | B = 10623,13546 | r7: 1 → 0, queued |
| 5 | r7 | r7 | D = 10501,13717 | r2 (C from D): 1 → 0, queued |
| 6 | r2 | r2 | C = 10410,13777 | r5: 1 → 0, queued |
| 7 | r5 | r5 | **SHOVEL = 10185,13797** | – |

r4 (`G is +0,-0 from H`) never fires because H is never described.

**Part 2** on a small input of my own (the tests use it) where `X` is unreachable forwards:

```
M is between P and Q      →  2M − P − Q = 0
P is +2,+0 from Q         →  P − Q = (2, 0)
M is at 5,5               →  M = (5, 5)
X is -1,+3 from Q         →  X − Q = (−1, 3)
Z is between X and UNKNOWN → 2Z − X − U = 0
```

1. Row 1: pivot M → `M − ½P − ½Q = (0, 0)`.
2. Row 2: no pivot in it; pivot P → `P − Q = (2, 0)`; eliminating P from row 1 gives `M − Q = (1, 0)`.
3. Row 3 `M = (5, 5)` minus the M row → `Q = (4, 5)`; pivot Q; eliminating Q: `M = (5, 5)`, `P = (6, 5)`.
4. Row 4 `X − Q = (−1, 3)` plus the Q row → **`X = (3, 8)`**.
5. Row 5 plus the X row → `2Z − U = (3, 8)`, normalised `Z − ½U = (1.5, 4)`: two unknowns in one row, so Z (and U) stay undetermined.

M, P, Q and X are determined (single-term rows); forward resolution would only have placed M.

## Implementation notes per language

| | C# (.NET 10) – AOT and JIT | C++23 | Go |
|---|---|---|---|
| Parse | `string.Split` into lines and words, **list patterns** in a `switch` expression (`[_, "is", "at", var xy]`, `[_, "is", var d, "from", var from]`, …), `long.Parse(span)` (accepts `+8`), `Dictionary<string,int>` for ids | `std::views::split` over a `string_view` (lines, then words), `std::from_chars` (strips a leading `+` first, `from_chars` rejects it), `std::unordered_map::try_emplace` | `strings.Lines` + `strings.Fields`, `strings.Cut`, `strconv.ParseInt` (accepts `+8`), `map[string]int` |
| Model | `enum Kind`, `readonly record struct Rule` with a `Dependencies` property built from collection expressions, `Point` record struct with `operator +` | `enum class Kind`, aggregate `struct Rule`, `Point` with `operator+` and defaulted `operator==` | `Kind` constants with `iota`, plain structs, `Point.String()` |
| Part 1 | `Queue<int>`, `List<int>?[]` waiting lists created with `??=`, `Point?[]` (nullable) positions | `std::queue<int>`, `std::views::enumerate`, `std::vector<std::optional<Point>>` | slice used as a queue (`ready = ready[1:]`), `[]bool` "known" flags + `[]Point` |
| Part 2 | `Fraction` record struct with operators and **`checked`** arithmetic (overflow throws), `Equation` class over `Dictionary<int,Fraction>`, LINQ `Where`/`Min`/`ToDictionary` | `constexpr` `Fraction` with `std::gcd`, `Equation` over `std::map<int,Fraction>` (ordered, so the smallest column is `begin()`), structured bindings | `Frac` value type with methods, `Equation` over `map[int]Frac`, `slices.Min(slices.Collect(maps.Keys(…)))` |
| Tests | `--self-test`: example positions of B, C, D, G unknown, part 1, solver = resolver on the example, backwards example (`3,8`), Z undetermined | `--self-test`: same checks | `go test`: same checks |

Both parts have **text answers** (`x,y`), so `Part1` and `Part2` return strings in all three languages; the only
harness change is that the benchmark loop folds the string *length* into its anti-optimisation sink.

**Language differences.** The algorithms and data layout are identical (dense ids, queue + counters for part 1,
sparse hash-map rows of exact fractions for part 2). Parsing costs about the same everywhere (≈ 215–240 µs; the
string → id hash map dominates). Part 1 is fastest in Go and C++ (≈ 35 µs) – plain slices / vectors and no
nullable wrappers – and ≈ 55 µs in C#. Part 2 is 95 % of the run time: C++ is fastest (`std::map` rows are small
and the fraction arithmetic inlines completely), Go is slowest – its built-in `map[int]Frac` operations (hashing,
randomised iteration, no inlining of the generic runtime map code) are comparatively heavy for such tiny rows, and
`slices.Collect(maps.Keys(…))` allocates to find the pivot. The zero value `Frac{0, 0}` also has to be special-cased. In C#, the
`checked` arithmetic and `Dictionary` enumeration cost a little.

**C# (AOT) vs C# (JIT)** use exactly the same sources. AOT is the self-contained Native AOT executable (machine code
produced at build time, no JIT, no runtime to load); JIT is the ordinary framework-dependent Release build whose
methods are compiled on first call and later recompiled by the tiered JIT with dynamic PGO. After the 600 ms warm-up
the JIT build is **faster in process** (5.03 ms vs 6.11 ms), most likely because dynamic PGO inlines and
devirtualises the `Dictionary<int, Fraction>` lookups, enumerators and LINQ calls of the hot elimination loop using
the observed run-time types, while AOT has to compile them ahead of time without profile data. As a whole process it is the opposite: ~80 ms (runtime start-up and JIT compilation of all the generic
code) versus 8.9 ms for AOT, and 37.7 MB of peak memory versus 4.9 MB.

## Results

| Part | Result |
|---|---|
| 1 | ✅ accepted |
| 2 | ✅ accepted |

All four implementations (C# AOT, C# JIT, C++, Go) produce identical answers on the real input (answers are not
published because the input is private).

**Benchmark summary** (details, charts and points below).

* In-process (parse + part 1 + part 2): C++ 4.43 ms, C# (JIT) 5.03 ms, C# (AOT) 6.11 ms, Go 6.13 ms. Part 2 (the
  exact linear solver) is ≈ 95 % of it; parse ≈ 220 µs and part 1 ≈ 35–55 µs are small.
* Whole process: C++ 5.86 ms, Go 8.41 ms, C# (AOT) 8.86 ms, **C# (JIT) 79.6 ms** (runtime start-up + JIT).
* Peak memory of the whole process: Go 3.0 MB, C++ 4.0 MB, C# (AOT) 4.9 MB, **C# (JIT) 37.7 MB**.
* Points: speed – C++ +1, Go −1 (Go and C# AOT are only 0.3 % apart, but 6.13 vs 6.11 ms at 3 significant digits);
  memory – Go +1, C# (JIT) −1.

<!-- BENCH:START -->
## Benchmarks

Measured 2026-12-07T06:36:28+01:00 on Intel(R) Xeon(R) Processor (8 logical cores), Debian GNU/Linux 13 (trixie), kernel 6.12.113+.
Toolchains: .NET 10.0.404, g++ (Debian 14.2.0-19) 14.2.0, go version go1.27.3 linux/amd64.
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
| C# (AOT) | 237.1 | 55.98 | 5817.8 | 6110.9 | 8.86 ± 0.82 | 7.68 | 4.9 |
| C# (JIT) | 228.6 | 54.61 | 4745.2 | 5028.4 | 79.56 ± 8.81 | 72.49 | 37.7 |
| C++ | 216.0 | 36.45 | 4174.4 | 4426.8 | 5.86 ± 0.55 | 5.10 | 4.0 |
| Go | 223.3 | 34.60 | 5868.6 | 6126.5 | 8.41 ± 0.89 | 7.29 | 3.0 |

**Chart colours:** on every chart the best bar is 🟩 green and the worst 🟥 red (among the four scored
implementations); everything else is blue. Lower is better everywhere.

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 680
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 7: speed (scored), parse+P1+P2 median (ms)"
    x-axis ["C# (AOT) 6.11", "C# (JIT) 5.03", "C++ 4.43", "Go 6.13"]
    y-axis "time, ms" 0 --> 8
    bar [6.11, 5.03, -8, -8]
    bar [-8, -8, 4.43, -8]
    bar [-8, -8, -8, 6.13]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 680
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 7: parse, in-process median (µs)"
    x-axis ["C# (AOT) 237.1", "C# (JIT) 228.6", "C++ 216", "Go 223.3"]
    y-axis "time, µs" 0 --> 300
    bar [-300, 228.6, -300, 223.3]
    bar [-300, -300, 216.0, -300]
    bar [237.1, -300, -300, -300]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 680
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 7: part 1, in-process median (µs)"
    x-axis ["C# (AOT) 56", "C# (JIT) 54.6", "C++ 36.4", "Go 34.6"]
    y-axis "time, µs" 0 --> 70
    bar [-70, 54.6, 36.4, -70]
    bar [-70, -70, -70, 34.6]
    bar [56.0, -70, -70, -70]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 680
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 7: part 2, in-process median (ms)"
    x-axis ["C# (AOT) 5.82", "C# (JIT) 4.75", "C++ 4.17", "Go 5.87"]
    y-axis "time, ms" 0 --> 7
    bar [5.82, 4.75, -7, -7]
    bar [-7, -7, 4.17, -7]
    bar [-7, -7, -7, 5.87]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 680
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 7: whole process, mean (ms)"
    x-axis ["C# (AOT) 8.86", "C# (JIT) 79.6", "C++ 5.86", "Go 8.41"]
    y-axis "time, ms" 0 --> 100
    bar [8.86, -100, -100, 8.41]
    bar [-100, -100, 5.86, -100]
    bar [-100, 79.6, -100, -100]
```

```mermaid
---
config:
  xyChart:
    showDataLabel: false
    width: 680
    height: 420
  themeVariables:
    xyChart:
      plotColorPalette: "#7ea7dc, #2ea44f, #d73a49"
---
xychart-beta
    title "Day 7: memory (scored), peak RSS of process (MB)"
    x-axis ["C# (AOT) 4.9", "C# (JIT) 37.7", "C++ 4", "Go 3"]
    y-axis "peak RSS, MB" 0 --> 50
    bar [4.9, -50, 4.0, -50]
    bar [-50, -50, -50, 3.0]
    bar [-50, 37.7, -50, -50]
```

### Points

Two separate categories, decided only among the four main implementations (C# AOT, C# JIT, C++, Go): **Speed**
(in-process parse + part 1 + part 2, median) and **Memory** (peak RSS of the whole process). Best 🟩 +1, worst 🟥 −1,
the rest 0; ties are judged on the displayed value (speed to 3 significant digits, memory to 0.1 MB) and tied
winners/losers split the point. Cumulative standings: [leaderboard in the root README](../README.md#leaderboard).

| Implementation | Speed (parse+P1+P2), µs | Speed pts | Peak RSS, MB | Memory pts | Day total |
|---|---:|:---:|---:|:---:|:---:|
| C# (AOT) | 6110.9 | 0 | 4.9 | 0 | 0 |
| C# (JIT) | 5028.4 | 0 | 37.7 | −1 | −1 |
| C++ | 4426.8 | +1 | 4.0 | 0 | +1 |
| Go | 6126.5 | −1 | 3.0 | +1 | 0 |

<!-- BENCH:END -->
