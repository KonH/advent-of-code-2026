# Per-day workflow

This is the exact procedure used for every day, so that each day (including automated runs) is produced the same
way. Day `N` is written as a plain number for scripts (`3`) and zero-padded as `NN` for paths (`03`).
Puzzles unlock at 00:00 EST (06:00 Europe/Belgrade); AoC 2026 has 12 days.

## 0. Environment

* Repository checked out at `/workspace/advent-of-code-2026`, branch `main`, `gh`/git authenticated as KonH.
* `AOC_SESSION` environment variable holds the adventofcode.com session cookie. **Never print, log or commit it.**
  All requests go through `scripts/common.sh` (`aoc_curl`) with the User-Agent
  `github.com/KonH/advent-of-code-2026 by KonH`.
* Toolchains: `$HOME/.dotnet` (.NET 10 SDK), g++ 14 / gcc (the latter builds the `scripts/maxrss.c` memory launcher), CMake, Go (`/usr/local/bin/go`), hyperfine,
  `mmdc` in `$HOME/.local/bin` (all put on `PATH` by `scripts/common.sh`).
  If something is missing (fresh machine), install: `apt-get install g++ clang cmake zlib1g-dev hyperfine`,
  `dotnet-install.sh --channel 10.0 --install-dir $HOME/.dotnet`, `npm i -g @mermaid-js/mermaid-cli`.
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
scripts/new-day.sh N        # copies template/ to dayNN/ with names substituted
```

## 3. Solve part 1 in all three languages (C# is then built as AOT and JIT)

* Edit `dayNN/{csharp/Solution.cs, cpp/solution.{hpp,cpp}, go/solution.go}`; keep the harness files
  (`Program.cs`, `main.cpp`, `main.go`) untouched apart from the input/answer types if a day needs them.
* Idiomatic per language: C# – LINQ/records/spans/pattern matching where natural; C++23 – STL containers,
  `<ranges>`, `<algorithm>`, `constexpr`, value semantics; Go – plain loops, slices, the `slices`/`maps`/`cmp` packages.
  The same algorithm in all three languages, so benchmarks compare languages and not algorithms.
* Add the statement examples as tests: `SelfTest.cs`, `tests.cpp`, `solution_test.go` (short examples only, never
  the real input). If useful, add a brute-force cross-check in the Go tests.

```bash
scripts/build.sh N && scripts/test.sh N && scripts/run.sh N     # run.sh must print AGREE
```

C# is always built and measured **twice from the same sources**: `csharp` = Native AOT (label "C# (AOT)") and
`csharp-jit` = ordinary framework-dependent Release build run by the JIT (label "C# (JIT)"). `csharp-jit` has no
directory of its own: `day_variants` lists it right after `csharp`, `build.sh` publishes it with
`-p:PublishAot=false` into `.bin/dayNN/csharp-jit`, and `test.sh`, `run.sh`, `bench.sh`, `report.py` handle it like any
other variant (so `run.sh` must print `AGREE` for AOT, JIT, C++ and Go).

An optional extra implementation may be added later (for example a performance-focused Go package in
`dayNN/go-fast/`, same CLI as the idiomatic `dayNN/go/`). `day_variants` in `scripts/common.sh` lists
`csharp`, `cpp`, `go`, then any `go-*` directory with a `go.mod`. `build.sh`, `test.sh`, `run.sh`,
`bench.sh` and `report.py` include every listed variant automatically; `run.sh` still requires all of
them to agree before an answer is considered ready to submit.

## 4. Submit part 1, then part 2

Only when **all implementations agree** (C# AOT, C# JIT, C++, Go, extras) (`run.sh` prints `AGREE`):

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
scripts/build.sh N                      # fresh release builds (C# AOT, C# JIT, C++, Go, extras)
scripts/bench.sh N                      # hyperfine + in-process medians + peak memory -> dayNN/bench/results.json
python3 scripts/report.py NN            # table + mermaid charts into dayNN/README.md, chart-*.mmd (time + memory)
scripts/render.sh N                     # PNGs in /workspace/aoc-reports/ (outside the repo), see below
python3 scripts/update_index.py         # root README index table
```

Benchmark method (fixed for all days): in-process – the input file is read once, then parse, part 1 and part 2
are timed separately for `BENCH_ITERS` (default 1000) iterations with the language's monotonic clock and the
median is reported (for C# JIT that is the warmed-up steady state); process – `hyperfine -N --warmup 5 --min-runs 30`
over the full program; **memory – peak resident set size (max RSS) of the whole process only** (no in-process memory
measurement): `scripts/peakmem.py` runs each binary `PEAKMEM_RUNS` (default 21) times through the static launcher
`scripts/maxrss.c` (`wait4`/`ru_maxrss`) and stores the median, in `results.json` as `peak_rss_kb`.
Build flags: C# Native AOT Release (`OptimizationPreference=Speed`, x86-64-v2 default); C# JIT: default framework-dependent
Release, tiered compilation and dynamic PGO at their defaults, no ReadyToRun; C++ g++ `-O3 -march=x86-64-v2`; Go default
`go build`. Run benchmarks when the machine is otherwise idle (check `uptime`), and do not run other heavy jobs meanwhile.

`scripts/render.sh N` writes **three PNGs** (white background) to `/workspace/aoc-reports/`, which are attached to the chat report:

* `dayNN-algo.png` – the algorithm flowchart (rendered from the first mermaid block of `dayNN/README.md` that
  starts with `flowchart`);
* `dayNN-time.png` – the four time charts (parse, part 1, part 2, whole process) for all variants including C# (JIT);
* `dayNN-mem.png` – the separate peak-memory chart (MB) of the whole process for all variants.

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
* results table and benchmark summary (the generated `<!-- BENCH -->` block has time and memory tables and charts).
  Do not publish answers.

## 7. Commit (exactly one commit per day)

```bash
git add -A dayNN README.md                      # plus any shared script/template changes made that day
git status --short                              # make sure no inputs/, .private/ or .bin/ files are staged
git commit -m "Day N: <puzzle title> (C#, C++, Go)"
git push origin main
```

## 8. Chat report (Russian)

The owner has not read the puzzle, so the report must explain it from scratch in plain, readable Russian
(no dense jargon, no answers). Send it as one chat message with the three PNGs from `/workspace/aoc-reports/`
(`dayNN-algo.png`, `dayNN-time.png`, `dayNN-mem.png`) and the commit URL. Template:

```
**День N: <название>**

**Условие.** Что на входе (простыми словами) и что надо найти. Маленький конкретный пример с разбором
(вход → ответ, почему именно так).
- Часть 1: …
- Часть 2: … (что изменилось по сравнению с частью 1)

**Подход и алгоритм.** Идея по шагам, почему это работает (почему найденное решение верное и наименьшее/лучшее),
сложность и почему не медленно (или что именно дорого). Схема алгоритма — на картинке dayNN-algo.png
(коротко пояснить, что на ней: разбор → часть 1 → часть 2 → ключевая проверка).

**Реализация и различия по языкам.** C# (AOT и JIT), C++, Go: как реализован разбор и главный цикл, что в языке
идиоматично и чем реализации отличаются; отдельно — чем C# AOT отличается от C# JIT (старт, память, скорость).

**Результат.** ✅/❌ по каждой части (без самих ответов).

**Бенчмарки.** Таблица: C# (AOT) | C# (JIT) | C++ | Go ×
(разбор, часть 1, часть 2 — в мкс, медиана внутри процесса; весь процесс — в мс; пиковая память процесса — в МБ).
Картинки: dayNN-time.png (время) и dayNN-mem.png (память — отдельный график, только весь процесс).
Короткий вывод: кто быстрее/экономнее и почему.

Коммит: <URL>
```

Explain every term the first time it is used (e.g. "период", "пиковая память = максимальный RSS процесса").
Keep numbers as measured in `results.json`.
