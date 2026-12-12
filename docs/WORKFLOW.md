# Per-day workflow

This is the exact procedure used for every day, so that each day (including automated runs) is produced the same
way. Day `N` is written as a plain number for scripts (`3`) and zero-padded as `NN` for paths (`03`).
Puzzles unlock at 00:00 EST (06:00 Europe/Belgrade); AoC 2026 has 12 days.

## 0. Environment

* Repository checked out at `/workspace/advent-of-code-2026`, branch `main`, `gh`/git authenticated as KonH.
* `AOC_SESSION` environment variable holds the adventofcode.com session cookie. **Never print, log or commit it.**
  All requests go through `scripts/common.sh` (`aoc_curl`) with the User-Agent
  `github.com/KonH/advent-of-code-2026 by KonH`.
* Toolchains: `$HOME/.dotnet` (.NET 10 SDK), g++ 14 / gcc (the latter builds the `scripts/maxrss.c` memory launcher), CMake, Go (`/usr/local/bin/go`),
  Rust stable via rustup (`$HOME/.cargo/bin`), CPython 3 (`/usr/bin/python3`, standard library only), GHC 9.10 via ghcup
  (`$HOME/.ghcup/bin`; only the boot packages `containers`, `array`, `deepseq` are used, no cabal/Hackage), hyperfine,
  `mmdc` in `$HOME/.local/bin` (all put on `PATH` by `scripts/common.sh`).
  If something is missing (fresh machine), install:
  ```bash
  apt-get install g++ clang cmake zlib1g-dev hyperfine python3 python3-pil libgmp-dev libffi-dev libncurses-dev
  dotnet-install.sh --channel 10.0 --install-dir $HOME/.dotnet
  npm i -g @mermaid-js/mermaid-cli
  curl --proto '=https' -sSf https://sh.rustup.rs | sh -s -- -y --profile minimal          # Rust stable
  curl --proto '=https' -sSf https://get-ghcup.haskell.org | BOOTSTRAP_HASKELL_NONINTERACTIVE=1 \
      BOOTSTRAP_HASKELL_MINIMAL=1 sh && ghcup install ghc 9.10.3 --set                   # GHC
  ```
* Be polite to the AoC server: inputs are cached in `inputs/`, the puzzle page is fetched only when needed
  (start of the day, after part 1 is accepted), never more than a few requests per day.

## 1. Fetch and read

```bash
scripts/fetch.sh N                                   # .private/dayNN.html + inputs/dayNN.txt (cached)
python3 scripts/puzzle_status.py .private/dayNN.html --text   # read the statement locally
```

`fetch.sh` prints `parts_solved=` and `accepted_partK=` – if a part is already solved (e.g. by hand), use the
accepted answer from the page and **do not submit again**.

## 2. Scaffold

```bash
scripts/new-day.sh N        # copies template/ to dayNN/ and optimized/template/ to optimized/dayNN/ (names substituted)
```

## 3. Solve part 1 in all six languages (C# is then built as AOT and JIT)

* Edit `dayNN/{csharp/Solution.cs, cpp/solution.{hpp,cpp}, go/solution.go, rust/src/solution.rs, python/solution.py,
  haskell/Solution.hs}`; keep the harness files (`Program.cs`, `main.cpp`, `main.go`, `rust/src/main.rs`,
  `python/main.py`, `haskell/Main.hs`) untouched apart from the input/answer types if a day needs them.
* Idiomatic per language: C# – LINQ/records/spans/pattern matching where natural; C++23 – STL containers,
  `<ranges>`, `<algorithm>`, `constexpr`, value semantics; Go – plain loops, slices, the `slices`/`maps`/`cmp` packages;
  Rust – iterators, `enum`/`match`, `FromStr`, `Vec`/`HashMap`, no `unsafe`, no external crates; Python – readable
  standard-library code (`dataclasses`, `collections`, comprehensions, big ints), no NumPy; Haskell – pure functions,
  ADTs, `Data.Map`/`IntMap`/`Set`/`Array`, folds, `NFData` instances so the harness can `force` results.
  The same algorithm in all languages, so benchmarks compare languages and not algorithms.
* Add the statement examples as tests: `SelfTest.cs`, `tests.cpp`, `solution_test.go`, `#[cfg(test)]` in
  `solution.rs`, `test_solution.py` (unittest), `SelfTest.hs` (`--self-test`) (short examples only, never the real input). If useful, add a brute-force cross-check in the Go tests.

```bash
scripts/build.sh N && scripts/test.sh N && scripts/run.sh N     # run.sh must print AGREE
```

C# is always built and measured **twice from the same sources**: `csharp` = Native AOT (label "C# (AOT)") and
`csharp-jit` = ordinary framework-dependent Release build run by the JIT (label "C# (JIT)"). `csharp-jit` has no
directory of its own: `day_variants` lists it right after `csharp`, `build.sh` publishes it with
`-p:PublishAot=false` into `.bin/dayNN/csharp-jit`, and `test.sh`, `run.sh`, `bench.sh`, `report.py` handle it like any
other variant (so `run.sh` must print `AGREE` for AOT, JIT, C++, Go, Rust, Python and Haskell).

`day_variants` in `scripts/common.sh` lists exactly `csharp`, `csharp-jit`, `cpp`, `go`, `rust`, `python`, `haskell`
(there are no extra/unscored variants in the baseline set any more; performance work goes into the separate
optimized set, section 5b). `run.sh` requires all of them to agree before an answer is considered ready to submit.

## 4. Submit part 1, then part 2

Only when **all implementations agree** (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell) (`run.sh` prints `AGREE`):

```bash
scripts/submit.sh N 1 <answer>     # prints CORRECT | WRONG | TOO_SOON <seconds> | ALREADY_DONE | UNKNOWN
```

* `CORRECT` → `scripts/fetch.sh N` again to get the part 2 text, solve part 2 the same way (step 3), then
  `scripts/submit.sh N 2 <answer>`.
* `WRONG` → re-read the statement, fix, re-verify agreement; wait at least 60 s between submissions.
* `TOO_SOON s` → wait `s` seconds, then resubmit the same answer.
* Day 12 traditionally has only one puzzle; part 2 is unlocked by having all other stars – then `Part2` stays a stub
  returning 0 and the README says so.

## 5. Benchmark and report

```bash
scripts/build.sh N                      # fresh release builds (C# AOT/JIT, C++, Go, Rust, Python, Haskell)
scripts/bench.sh N                      # hyperfine + in-process medians + peak memory -> dayNN/bench/results.json
python3 scripts/report.py NN            # table + mermaid charts into dayNN/README.md, chart-*.mmd (time + memory)
scripts/render.sh N                     # PNGs in /workspace/aoc-reports/ (outside the repo), see below
python3 scripts/update_index.py         # root README index table + points leaderboard (scripts/leaderboard.py)
python3 scripts/leaderboard.py --png /workspace/aoc-reports/leaderboard.png   # leaderboard image
```

Benchmark method (fixed for all days): in-process – the input file is read once, then parse, part 1 and part 2
are timed separately for `BENCH_ITERS` (default 1000) iterations with the language's monotonic clock and the
median is reported (the C# harness warms up for 600 ms first, so C# JIT is measured at its tiered-JIT steady state;
the Rust, Python and Haskell harnesses stop early after a 10 s budget but always do at least 5 iterations – the
iteration count is stored as `inproc_iterations` and noted under the tables; Haskell results are fully evaluated with
`Control.DeepSeq.force` inside the timed region); process – `hyperfine -N --warmup 5 --min-runs 30`
over the full program; **memory – peak resident set size (max RSS) of the whole process only** (no in-process memory
measurement): `scripts/peakmem.py` runs each binary `PEAKMEM_RUNS` (default 21) times through the static launcher
`scripts/maxrss.c` (`wait4`/`ru_maxrss`) and stores the median, in `results.json` as `peak_rss_kb`.
Build flags: C# Native AOT Release (`OptimizationPreference=Speed`, x86-64-v2 default); C# JIT: default framework-dependent
Release, tiered compilation and dynamic PGO at their defaults, no ReadyToRun; C++ g++ `-O3 -march=x86-64-v2`; Go default
`go build`; Rust `cargo build --release` (opt-level 3, edition 2024, no external crates); Python CPython 3 run
directly (bytecode precompiled with `compileall`); Haskell `ghc -O2 --make` with `-fno-full-laziness -fno-cse` in
`Main.hs` (so the benchmark loop really recomputes every iteration). Run benchmarks when the machine is otherwise idle (check `uptime`), and do not run other heavy jobs meanwhile.

### Highlighting and points (fully automatic, rules in `scripts/scoring.py`)

* **Charts:** on every chart (speed total, parse, part 1, part 2, whole process, memory) the best bar is **green** and
  the worst **red**, the rest blue (🟩/🟥 in prose). `xychart-beta` has no per-bar colors, so `report.py` draws one
  bar series per color at the same x positions and puts the filler value `−axis max` (far below the axis, so nothing is
  drawn) in the other series; the value is printed in the x-axis label. Verified in mermaid-cli 12.2 and in mermaid 11.4.1 / 11.12.3 (browser renderers like GitHub's).
* **Points, two separate categories per day**, decided only among the seven main variants (C# AOT, C# JIT, C++, Go,
  Rust, Python, Haskell):
  * **Speed (weighted, in-process medians):** best part 1 time +0.25 / worst −0.25; best part 2 time +0.25 / worst
    −0.25; best total (parse + part 1 + part 2) +0.5 / worst −0.5. So a day's speed points range from −1 to +1.
  * **Memory:** peak RSS of the whole process, best +1 / worst −1.
  * Others 0. Ties are judged on the displayed value (times 3 significant digits, memory 0.1 MB) and tied winners/losers
    share the weight equally (two tied best totals get +0.25 each); if everyone ties in a component nobody scores in it
    (e.g. a day-12 stub part 2). A day whose part 2 is a stub or absent is listed in `NO_PART2_DAYS` in
    `scoring.py` (day 12): its part 2 speed component awards no points in either set, even if the stub timings
    differ on the displayed value (they only measure call overhead). The green/red colours of the speed-total chart follow the total; the part 1 / part 2
    charts are coloured by their own times.
* `report.py` writes the day's **Points** table into `dayNN/README.md` (columns: part 1 / part 2 / total speed points,
  speed sum, memory, day total); `update_index.py` (via `leaderboard.py`) regenerates the
  cumulative **Leaderboard** (per category, total, per-day breakdown; up to 3 decimals) in the root README from every `results.json`. Nothing is
  edited by hand.

`scripts/render.sh N` writes **three PNGs** (white background) to `/workspace/aoc-reports/`, which are attached to the chat report:

* `dayNN-algo.png` – the algorithm flowchart (rendered from the first mermaid block of `dayNN/README.md` that
  starts with `flowchart`);
* `dayNN-time.png` – the five time charts (speed total, parse, part 1, part 2, whole process) for all variants including C# (JIT);
* `dayNN-mem.png` – the separate peak-memory chart (MB) of the whole process for all variants.

and `leaderboard.png` (cumulative standings, from `leaderboard.py --png`), attached to the chat report as well.

## 5b. Optimized set (same day, same commit)

After both parts are accepted and the baseline is benchmarked, solve the day **again** in `optimized/dayNN/`
(created by `new-day.sh` from `optimized/template/`), all seven variants, with one goal: the lowest in-process time
(parse + part 1 + part 2) on the benchmark machine. Rules and build flags: `optimized/README.md` (same answers, same
tests, same protocol, no caching across iterations, parse starts from raw bytes, standard libraries only, generic
inputs must still work through a validated fallback). Typical levers: a better algorithm first, then flat
fixed-size data, SWAR / AVX-512 (`std::arch`, `Vector512`, `simd/archsimd` with `GOEXPERIMENT=simd` in `go/build.env`),
branch-free inner loops; Python – push every per-element loop into C builtins (big integers, `bytes` methods, `map`,
set algebra); Haskell – strict `ByteString`, unboxed `ST` arrays.

```bash
scripts/build.sh -O N && scripts/test.sh -O N
scripts/run.sh -O N                     # must print AGREE *and* "(identical to the baseline answers)"
scripts/bench.sh -O N                   # -> optimized/dayNN/bench/results.json (same protocol)
python3 scripts/report.py -O NN         # bench block with ghost charts + "Optimized vs baseline" table
scripts/render.sh -O N                  # optimized-dayNN-time.png, optimized-dayNN-mem.png in /workspace/aoc-reports/
python3 scripts/update_index.py         # both leaderboards in the root README + optimized/README.md day index
python3 scripts/leaderboard.py --optimized --png /workspace/aoc-reports/optimized-leaderboard.png
```

* **Ghost charts:** every optimized chart (speed total, parse, part 1, part 2, whole process, memory) first draws the
  same language's *baseline* value as a translucent bar (the same colour with alpha `59` ≈ 35 %, 8-digit hex
  `#RRGGBBAA` in `plotColorPalette`), then the solid optimized bar at the same x position; green/red follow the
  optimized values; the x-axis label is `<lang> <optimized value> (<change vs baseline>)`, e.g. `Rust 0.069 (−99%)`.
  Verified in mermaid-cli (SVG `fill` with alpha). If a renderer ever ignores the alpha, fall back to a lighter tint
  of the colour (`GHOST_ALPHA` in `report.py`).
* **Optimized points** use the same rules (`scoring.py`), decided only among the seven optimized variants; the
  optimized leaderboard adds per language **Δ points vs baseline** (optimized minus baseline points over the same
  days) and the **speed-up** (baseline / optimized scored time, geometric mean over the days).
* **Document** `optimized/dayNN/README.md` (template in `optimized/template/README.md`, English): where the baseline
  spends its time (numbers from `dayNN/bench/results.json`), the optimizations shared by all languages with measured
  before → after, a per-language table, what did not work / limits, correctness tests. Never claim a technique that
  is not in the code; quote only measured numbers.

## 6. Document

Fill in `dayNN/README.md` (from the template), in English and in my own words – never copy the puzzle text. It must
be understandable by someone who has not read the puzzle:

* title and status line (`⭐⭐ both parts accepted` / `⭐ part 1 accepted` / `in progress`);
* problem in plain words, with a **tiny concrete example** and what each part asks;
* approach: the idea step by step, why it is correct, complexity, and why it is fast enough (or what makes it slow);
* **algorithm as a mermaid `flowchart`** covering parse, part 1, part 2 and the key step(s) (the first `flowchart`
  block is what `render.sh` turns into `dayNN-algo.png`; keep it readable – roughly 25 nodes at most; `flowchart LR`
  with a subgraph per sub-procedure worked well on day 4);
* a **worked small example** (table or step list) that follows the algorithm by hand;
* per-language implementation table and differences, including **C# (AOT) vs C# (JIT)**;
* results table and benchmark summary (the generated `<!-- BENCH -->` block has time and memory tables, the highlighted charts
  and the day's points table). Do not publish answers.

## 7. Commit (exactly one commit per day)

```bash
git add -A dayNN optimized/dayNN optimized/README.md README.md   # plus any shared script/template changes made that day
git status --short                              # no inputs/, .private/, .bin/, target/, bin/, obj/, *.test files staged
git commit -m "Day N: <puzzle title> (C#, C++, Go, Rust, Python, Haskell) + optimized set"
git push origin main
```

## 8. Chat report (Russian)

The owner has not read the puzzle, so the report must explain it from scratch in plain, readable Russian
(no dense jargon, no answers). Send it as one chat message with the PNGs from `/workspace/aoc-reports/`
(`dayNN-algo.png`, `dayNN-time.png`, `dayNN-mem.png`, `leaderboard.png`, `optimized-dayNN-time.png`,
`optimized-dayNN-mem.png`, `optimized-leaderboard.png`) and the commit URL. Template:

```
**День N: <название>**

**Условие.** Что на входе (простыми словами) и что надо найти. Маленький конкретный пример с разбором
(вход → ответ, почему именно так).
- Часть 1: …
- Часть 2: … (что изменилось по сравнению с частью 1)

**Подход и алгоритм.** Идея по шагам, почему это работает (почему найденное решение верное и наименьшее/лучшее),
сложность и почему не медленно (или что именно дорого). Схема алгоритма — на картинке dayNN-algo.png
(коротко пояснить, что на ней: разбор → часть 1 → часть 2 → ключевая проверка).

**Реализация и различия по языкам.** C# (AOT и JIT), C++, Go, Rust, Python, Haskell: как реализован разбор и главный цикл, что в языке
идиоматично и чем реализации отличаются; отдельно — чем C# AOT отличается от C# JIT (старт, память, скорость).

**Результат.** ✅/❌ по каждой части (без самих ответов).

**Бенчмарки.** Таблица: C# (AOT) | C# (JIT) | C++ | Go | Rust | Python | Haskell ×
(разбор, часть 1, часть 2 — в мкс, медиана внутри процесса; весь процесс — в мс; пиковая память процесса — в МБ).
Картинки: dayNN-time.png (время) и dayNN-mem.png (память — отдельный график, только весь процесс).
На графиках лучший столбец зелёный, худший красный. Короткий вывод: кто быстрее/экономнее и почему.

**Очки дня.** Две отдельные категории. Скорость — взвешенная: лучшее время части 1 +0.25 / худшее −0.25,
лучшее время части 2 +0.25 / худшее −0.25, лучшее суммарное время (разбор + часть 1 + часть 2) +0.5 / худшее −0.5.
Память — лучший +1 / худший −1 (пиковый RSS). При равенстве (по отображаемому значению) очки делятся поровну.
Таблица: вариант | ч.1 | ч.2 | сумма |
очки за скорость | очки за память | итого за день.

**Сводная таблица очков (накопительно).** Из корневого README (блок Leaderboard): место, вариант, скорость, память,
итого + разбивка по дням; картинка leaderboard.png.

**Оптимизированный набор.** Что ускорено и почему быстрее (общая идея + по языкам, коротко). Таблица:
вариант | базовая сумма, мкс | оптимизированная сумма, мкс | ускорение ×. Картинки optimized-dayNN-time.png и
optimized-dayNN-mem.png: полупрозрачный «призрак» за каждым столбцом — базовый результат того же языка, в подписи
значение и изменение в %. Очки дня оптимизированного набора (те же правила, отдельный зачёт) и сводная
оптимизированная таблица: место, вариант, скорость, память, итого, Δ очков к базовому зачёту, ускорение (среднее
геометрическое); картинка optimized-leaderboard.png. Что не получилось ускорить и почему.

Коммит: <URL>
```

Explain every term the first time it is used (e.g. "период", "пиковая память = максимальный RSS процесса").
Keep numbers as measured in `results.json`.
