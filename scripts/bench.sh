#!/usr/bin/env bash
# Usage: scripts/bench.sh <day>
# 1) hyperfine: whole-process wall time (startup + read + parse + both parts), warmup 5, min 30 runs, no shell.
# 2) in-process: each binary run with --bench ITERS; it reports the median ns of parse/part1/part2.
# Result: dayNN/bench/results.json (committed), then scripts/report.py renders markdown + mermaid.
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); IN="$ROOT/inputs/day$D.txt"; OUT="$ROOT/.bin/day$D"
ITERS="${BENCH_ITERS:-1000}"
mkdir -p "$ROOT/day$D/bench"
hyperfine -N --warmup 5 --min-runs 30 --export-json "$OUT/hyperfine.json" \
  -n csharp "$OUT/csharp/day$D $IN" -n cpp "$OUT/cpp/day$D $IN" -n go "$OUT/go/day$D $IN"
for L in csharp cpp go; do
  "$OUT/$L/day$D" "$IN" --bench "$ITERS" | grep '^bench' > "$OUT/inproc-$L.txt"
  cat "$OUT/inproc-$L.txt"
done
python3 "$ROOT/scripts/collect_bench.py" "$D" "$ITERS"
