#!/usr/bin/env bash
# Usage: scripts/bench.sh [--optimized] <day>
# 1) hyperfine: whole-process wall time (startup + read + parse + both parts), warmup 5, min 30 runs, no shell.
# 2) in-process: each binary run with --bench ITERS; it reports the median ns of parse/part1/part2.
# 3) peak memory: scripts/peakmem.py - max resident set size of the whole process, median of 21 fresh runs.
# Every variant from day_variants is included (C# AOT, C# JIT, C++, Go, Rust, Python, Haskell).
# Result: <set dir>/dayNN/bench/results.json (committed), then scripts/report.py renders markdown + mermaid.
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); IN="$ROOT/inputs/day$D.txt"; OUT="$(day_out "$1")"; SRC="$(day_src "$1")"
ITERS="${BENCH_ITERS:-1000}"
mapfile -t VARIANTS < <(day_variants "$1")
mkdir -p "$SRC/bench"
hf_args=()
for v in "${VARIANTS[@]}"; do
  hf_args+=(-n "$v" "$OUT/$v/day$D $IN")
done
hyperfine -N --warmup 5 --min-runs 30 --export-json "$OUT/hyperfine.json" "${hf_args[@]}"
for v in "${VARIANTS[@]}"; do
  "$OUT/$v/day$D" "$IN" --bench "$ITERS" | grep '^bench' > "$OUT/inproc-$v.txt"
  cat "$OUT/inproc-$v.txt"
done
python3 "$ROOT/scripts/peakmem.py" "$D" "${PEAKMEM_RUNS:-21}"
python3 "$ROOT/scripts/collect_bench.py" "$D" "$ITERS"
