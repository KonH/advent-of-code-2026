# Per-day workflow

This is the exact procedure used for every day, so that each day (including automated runs) is produced the same
way. Day `N` is written as a plain number for scripts (`3`) and zero-padded as `NN` for paths (`03`).
Puzzles unlock at 00:00 EST (06:00 Europe/Belgrade); AoC 2026 has 12 days.

## 0. Environment

* Repository checked out at `/workspace/advent-of-code-2026`, branch `main`, `gh`/git authenticated as KonH.
* `AOC_SESSION` environment variable holds the adventofcode.com session cookie. **Never print, log or commit it.**
  All requests go through `scripts/common.sh` (`aoc_curl`) with the User-Agent
  `github.com/KonH/advent-of-code-2026 by KonH`.
* Toolchains: `$HOME/.dotnet` (.NET 10 SDK), g++ 14, CMake, Go (`/usr/local/bin/go`), hyperfine,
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

## 3. Solve part 1 in all three languages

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

An optional extra implementation may be added later (for example a performance-focused Go package in
`dayNN/go-fast/`, same CLI as the idiomatic `dayNN/go/`). `day_variants` in `scripts/common.sh` lists
`csharp`, `cpp`, `go`, then any `go-*` directory with a `go.mod`. `build.sh`, `test.sh`, `run.sh`,
`bench.sh` and `report.py` include every listed variant automatically; `run.sh` still requires all of
them to agree before an answer is considered ready to submit.

## 4. Submit part 1, then part 2

Only when **all three implementations agree** (`run.sh` prints `AGREE`):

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
scripts/build.sh N                      # fresh release builds
scripts/bench.sh N                      # hyperfine + in-process medians -> dayNN/bench/results.json
python3 scripts/report.py NN            # table + mermaid charts into dayNN/README.md, chart-*.mmd
scripts/render.sh N [out.png]           # PNG: /workspace/aoc-reports/dayNN.png (outside the repo) by default
python3 scripts/update_index.py         # root README index table
```

Benchmark method (fixed for all days): in-process – the input file is read once, then parse, part 1 and part 2
are timed separately for `BENCH_ITERS` (default 1000) iterations with the language's monotonic clock and the
median is reported; process – `hyperfine -N --warmup 5 --min-runs 30` over the full program. Build flags: C# Native
AOT Release (`OptimizationPreference=Speed`, x86-64-v2 default), C++ g++ `-O3 -march=x86-64-v2`, Go default `go build`.
Run benchmarks when the machine is otherwise idle (check `uptime`), and do not run other heavy jobs meanwhile.

## 6. Document

Fill in `dayNN/README.md` (from the template), in English and in my own words – never copy the puzzle text:
title, status line (`⭐⭐ both parts accepted` / `⭐ part 1 accepted` / `in progress`), problem summary, approach,
per-language implementation table and differences, results table. Do not publish answers.

## 7. Commit (exactly one commit per day)

```bash
git add -A dayNN README.md                      # plus any shared script/template changes made that day
git status --short                              # make sure no inputs/, .private/ or .bin/ files are staged
git commit -m "Day N: <puzzle title> (C#, C++, Go)"
git push origin main
```

## 8. Chat report (Russian)

Send the owner a short report in Russian: task description, approach, implementation details and differences
between languages, result (both parts accepted or not – without the answers), key benchmark numbers, the PNG from
`/workspace/aoc-reports/dayNN.png`, and the commit URL.
