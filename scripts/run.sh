#!/usr/bin/env bash
# Usage: scripts/run.sh [--optimized] <day> [input]
# Runs every release binary on the input and checks that all answers agree.
# On agreement writes <out>/answers.txt (git-ignored, the answers come from private input).
# Optimized set: the answers must also be identical to the baseline set's .bin/dayNN/answers.txt (if present),
# i.e. to the answers accepted by Advent of Code.
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); IN="${2:-$ROOT/inputs/day$D.txt}"; OUT="$(day_out "$1")"
mapfile -t VARIANTS < <(day_variants "$1")
declare -A RES
first=""
agree=1
for v in "${VARIANTS[@]}"; do
  RES[$v]=$("$OUT/$v/day$D" "$IN")
  echo "-- $v"; echo "${RES[$v]}"
  if [[ -z "$first" ]]; then first="${RES[$v]}"
  elif [[ "${RES[$v]}" != "$first" ]]; then agree=0; fi
done
if [[ $agree -eq 1 && $AOC_SET == optimized && -z "${2:-}" ]]; then
  base="$ROOT/.bin/day$D/answers.txt"
  if [[ -f "$base" ]]; then
    if [[ "$(cat "$base")" != "$first" ]]; then echo "MISMATCH with the baseline answers ($base)" >&2; exit 1; fi
    echo "(identical to the baseline answers)"
  else
    echo "warning: no baseline answers at $base to compare with" >&2
  fi
fi
if [[ $agree -eq 1 ]]; then
  echo "$first" > "$OUT/answers.txt"; echo "AGREE"
else
  echo "MISMATCH" >&2; exit 1
fi
