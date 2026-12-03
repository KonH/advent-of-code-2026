#!/usr/bin/env bash
# Usage: scripts/run.sh <day> [input]
# Runs the three release binaries on the input and checks that all answers agree.
# On agreement writes .bin/dayNN/answers.txt (git-ignored, the answers come from private input).
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); IN="${2:-$ROOT/inputs/day$D.txt}"; OUT="$ROOT/.bin/day$D"
declare -A RES
for L in csharp cpp go; do
  RES[$L]=$("$OUT/$L/day$D" "$IN")
  echo "-- $L"; echo "${RES[$L]}"
done
if [[ "${RES[csharp]}" == "${RES[cpp]}" && "${RES[cpp]}" == "${RES[go]}" ]]; then
  echo "${RES[go]}" > "$OUT/answers.txt"; echo "AGREE"
else
  echo "MISMATCH" >&2; exit 1
fi
