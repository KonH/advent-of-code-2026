#!/usr/bin/env bash
# Usage: scripts/run.sh <day> [input]
# Runs every release binary on the input and checks that all answers agree
# (the three language solutions, plus any extra variants such as go-fast).
# On agreement writes .bin/dayNN/answers.txt (git-ignored, the answers come from private input).
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); IN="${2:-$ROOT/inputs/day$D.txt}"; OUT="$ROOT/.bin/day$D"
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
if [[ $agree -eq 1 ]]; then
  echo "$first" > "$OUT/answers.txt"; echo "AGREE"
else
  echo "MISMATCH" >&2; exit 1
fi
