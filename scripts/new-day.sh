#!/usr/bin/env bash
# Usage: scripts/new-day.sh <day>
# Creates both sets for a new day (same CLI/bench harness in every language):
#   dayNN/            from template/            (baseline: idiomatic C#, C++, Go, Rust, Python, Haskell + README skeleton)
#   optimized/dayNN/  from optimized/template/  (optimized set: same skeletons with the optimisation build settings)
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); N=$(day_num "$1")
for pair in "template:day$D" "optimized/template:optimized/day$D"; do
  TPL="$ROOT/${pair%%:*}"; DST="$ROOT/${pair#*:}"
  [[ -e "$DST" ]] && { echo "$DST already exists" >&2; exit 1; }
  cp -r "$TPL" "$DST"
  mv "$DST/csharp/Day__DD__.csproj" "$DST/csharp/Day$D.csproj"
  rm -rf "$DST/rust/target" "$DST/python/__pycache__"
  grep -rl '__D' "$DST" | xargs sed -i -e "s/__DD__/$D/g" -e "s/__D__/$N/g"
  echo "created $DST"
done
