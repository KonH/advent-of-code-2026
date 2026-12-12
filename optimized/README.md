# Optimized set – maximum run-time optimisation

The idiomatic solutions in [`dayNN/`](../README.md) (the **baseline set**) are written the way each language is
normally written. This folder holds a second, independent set of the same puzzles in the same seven variants
(C# AOT, C# JIT, C++, Go, Rust, Python, Haskell), written with one goal: **the lowest in-process run time** on the
benchmark machine. It is scored separately – see the
[optimized leaderboard](../README.md#optimized-leaderboard) in the root README – and every chart shows the
baseline result of the same language as a translucent "ghost" bar behind the solid optimized bar.

```
optimized/
  README.md          this file: rules, build flags, common techniques
  template/          skeletons copied by scripts/new-day.sh (same CLI + bench harness, optimisation build settings)
  dayNN/
    README.md        what was optimised and why, with numbers; generated benchmark block (ghost charts, speed-ups)
    csharp/ cpp/ go/ rust/ python/ haskell/   same layout and command-line contract as the baseline
    bench/           results.json + chart-*.mmd (same format as the baseline)
```

## Rules (fairness)

* **Same answers.** `scripts/run.sh -O N` must print `AGREE`: all seven variants agree with each other and with the
  baseline answers recorded in `.bin/dayNN/answers.txt`. Answers are never re-submitted to Advent of Code.
* **Same tests.** Every variant keeps the puzzle examples as tests (`--self-test`, `go test`, `cargo test`,
  `unittest`); most add brute-force or randomised comparisons for the shortcuts they take.
* **Same protocol, same machine.** Identical bench harnesses (`--bench N`, median of parse / part 1 / part 2, the
  600 ms C# warm-up, the 10 s budget), identical `hyperfine` and peak-RSS measurements, the same input file.
* **No shortcuts across the timer.** `parse` must build the complete representation from the raw bytes (the
  harnesses pass the file contents as bytes instead of a decoded string – a decode is not part of any puzzle);
  part 1 and part 2 are independent and recompute everything they need from the parsed input; nothing is cached
  between benchmark iterations. Constant, input-independent tables (a 256-byte lookup table, multiples of p, ...)
  are allowed and are part of the program.
* **No extra libraries.** Python uses the standard library only, Haskell only GHC boot packages (base, bytestring,
  containers, array, deepseq, ghc-prim), Rust no crates, C# no NuGet packages, Go no modules, C++ the standard
  library plus compiler intrinsics.
* **Generic inputs still work.** Fast paths for the real input's shape (fixed-width records, ≤ 8-letter names, a
  complete grid, ...) are validated and fall back to a general path when the input looks different.

## Build flags

All flags live next to the sources (`CMakeLists.txt`, `*.csproj`, `Cargo.toml` + `.cargo/config.toml`,
`build.env`, `OPTIONS_GHC` pragmas) and are applied by `scripts/build.sh -O N`.

| Variant | Baseline set | Optimized set |
|---|---|---|
| C++ (g++ 14) | CMake Release: `-O3 -DNDEBUG -march=x86-64-v2` | `-O3 -DNDEBUG -march=native -flto=auto -fno-plt` (+ `-fprofile-generate` / `-fprofile-use` PGO when the day's `cpp/` contains a `pgo` marker file; no day uses it so far – it did not pay off at these run times) |
| Rust (stable) | `--release`, `opt-level = 3` | `opt-level = 3`, `lto = "fat"`, `codegen-units = 1`, `panic = "abort"`; `.cargo/config.toml`: `-C target-cpu=native` |
| C# (AOT) (.NET 10) | `PublishAot`, `OptimizationPreference=Speed`, `InvariantGlobalization`, `IlcGenerateStackTraceData=false` | the same + `IlcInstructionSet=native` (AVX2 / AVX-512 / BMI2 in AOT code), `AllowUnsafeBlocks`, `UseSystemResourceKeys`, workstation non-concurrent GC (`ServerGarbageCollection=false`, `ConcurrentGarbageCollection=false`) |
| C# (JIT) | same project, `PublishAot=false`, framework-dependent | same project as the optimized AOT build, `PublishAot=false`; tiered JIT + dynamic PGO (`TieredPGO`); the JIT always targets the CPU it runs on |
| Go | `go build` | `GOAMD64=v3` (AVX2 / BMI2 / FMA instruction selection); days 4 and 6 add `GOEXPERIMENT=simd` for the experimental `simd/archsimd` package (AVX-512 vectors) |
| Python 3.13 (CPython) | `python3` | `python3 -S` (no `site` import at start-up); standard library only |
| Haskell (GHC 9.10) | `ghc -O2`, `-fno-full-laziness -fno-cse` in `Main.hs` (keeps benchmark iterations from being shared) | the same; the speed comes from the code (strict `ByteString` input, unboxed `ST` arrays, `unsafeAt` / `unsafeRead`, primops such as `timesWord2#`) |

The benchmark machine is an Intel Xeon with AVX2, AVX-512 (F/BW/VL/VBMI/VBMI2/VPOPCNTDQ) and BMI2; binaries built
with `native` / `v3` targets are therefore not portable to older CPUs. Where it was cheap to keep, the vector code
has a scalar fallback (`#[cfg(target_feature)]` in Rust, `IsSupported` checks in C#); the C++ and Go builds simply
target this machine.

## Common techniques

* **Bytes in, no decoding:** parsers work on raw bytes; numbers and names are converted 8 bytes at a time with SWAR
  arithmetic (`x = x*10 + (x >> 8)` and two multiply-shift steps for an 8-digit number; a letter/digit test for 8
  bytes at once), separators are found 64 bytes at a time with AVX-512 compare masks.
* **Fixed-size data instead of containers:** flat arrays with fixed strides (4-slot adjacency rows, 64-bit bit-set
  windows, structure-of-arrays rule tables) instead of maps of lists; open-addressing hash tables keyed by the name
  bytes themselves.
* **Better algorithms where the baseline was generic:** e.g. day 3 fixes one corner and counts all edge lengths at
  once with bit windows, day 6 walks the grid locally instead of running BFS, day 7 collapses offset rules with a
  weighted union-find and solves the remaining sparse system modulo a prime, day 8 maps whole ranges of positions
  instead of single letters.
* **Python:** no Python bytecode per element – the work is pushed into C-implemented builtins (`bytes.translate`,
  `bytes.count`, big-integer bit operations, `map`, set algebra, slicing).
* **Haskell:** strict `ByteString` input, unboxed arrays in `ST`, explicit strict loops instead of lazy folds,
  `Word64` SWAR where it helps.

## Running

Every script takes `-O` / `--optimized` (or `AOC_SET=optimized`) to work on this set:

```bash
scripts/build.sh -O 3 && scripts/test.sh -O 3 && scripts/run.sh -O 3   # build, examples, AGREE vs the baseline
scripts/bench.sh -O 3 && python3 scripts/report.py -O 03 && scripts/render.sh -O 3
python3 scripts/leaderboard.py                                         # rewrites both leaderboards in README.md
python3 scripts/leaderboard.py --optimized --png optimized-leaderboard.png
```

## Days

<!-- OPT-DAYS:START -->
| Day | Puzzle | Fastest optimized (parse+P1+P2) | Speed-up per language (baseline / optimized total) | Details |
|---:|---|---|---|---|
| 1 | [Dusty Shed](https://adventofcode.com/2026/day/1) | C++ – 0.99 µs | C# (AOT) 64.0×, C# (JIT) 46.3×, C++ 50.1×, Go 55.5×, Rust 50.5×, Python 3.3×, Haskell 211.0× | [optimized/day01](day01/README.md) |
| 2 | [Fulminating Farmland](https://adventofcode.com/2026/day/2) | C++ – 0.19 µs | C# (AOT) 51.6×, C# (JIT) 31.3×, C++ 18.9×, Go 4.2×, Rust 9.1×, Python 11.0×, Haskell 6.7× | [optimized/day02](day02/README.md) |
| 3 | [Foggy Forest](https://adventofcode.com/2026/day/3) | Rust – 307.9 µs | C# (AOT) 26.6×, C# (JIT) 21.5×, C++ 29.6×, Go 30.0×, Rust 25.1×, Python 6.6×, Haskell 42.9× | [optimized/day03](day03/README.md) |
| 4 | [Perilous Pier](https://adventofcode.com/2026/day/4) | Rust – 15.1 µs | C# (AOT) 12.7×, C# (JIT) 11.6×, C++ 27.8×, Go 6.5×, Rust 28.2×, Python 4.0×, Haskell 5.7× | [optimized/day04](day04/README.md) |
| 5 | [Rhythmic Factory](https://adventofcode.com/2026/day/5) | C++ – 67.8 µs | C# (AOT) 4.3×, C# (JIT) 4.1×, C++ 9.5×, Go 7.5×, Rust 14.3×, Python 2.7×, Haskell 24.7× | [optimized/day05](day05/README.md) |
| 6 | [Obscured Airfield](https://adventofcode.com/2026/day/6) | Rust – 21.4 µs | C# (AOT) 9.0×, C# (JIT) 8.5×, C++ 12.2×, Go 8.3×, Rust 14.8×, Python 3.5×, Haskell 106.1× | [optimized/day06](day06/README.md) |
| 7 | [Lava Flows](https://adventofcode.com/2026/day/7) | Rust – 69.4 µs | C# (AOT) 41.5×, C# (JIT) 39.8×, C++ 40.6×, Go 50.3×, Rust 79.5×, Python 11.1×, Haskell 10.0× | [optimized/day07](day07/README.md) |
| 8 | [Word Pass](https://adventofcode.com/2026/day/8) | C++ – 0.31 µs | C# (AOT) 4.6×, C# (JIT) 4.5×, C++ 3.9×, Go 3.2×, Rust 4.2×, Python 7.4×, Haskell 8.7× | [optimized/day08](day08/README.md) |
| 9 | [Peaceful Parlor](https://adventofcode.com/2026/day/9) | C++ – 206.7 µs | C# (AOT) 23.2×, C# (JIT) 28.0×, C++ 21.9×, Go 14.7×, Rust 19.5×, Python 148.9×, Haskell 163.0× | [optimized/day09](day09/README.md) |
| 10 | [Icy Expanse](https://adventofcode.com/2026/day/10) | C++ – 1.28 ms | C# (AOT) 30.8×, C# (JIT) 30.0×, C++ 40.0×, Go 32.6×, Rust 32.9×, Python 17.3×, Haskell 11.5× | [optimized/day10](day10/README.md) |
| 11 | [Sprawling Warehouse](https://adventofcode.com/2026/day/11) | C++ – 406.4 µs | C# (AOT) 49.0×, C# (JIT) 26.9×, C++ 36.4×, Go 42.3×, Rust 18.1×, Python 6.5×, Haskell 107.8× | [optimized/day11](day11/README.md) |
| 12 | [Unfathomable Workshop](https://adventofcode.com/2026/day/12) | C++ – 1.61 ms | C# (AOT) 28.5×, C# (JIT) 27.7×, C++ 26.8×, Go 33.8×, Rust 18.1×, Python 14.8×, Haskell 58.5× | [optimized/day12](day12/README.md) |
<!-- OPT-DAYS:END -->
