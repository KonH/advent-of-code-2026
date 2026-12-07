#!/usr/bin/env bash
# Usage: scripts/new-day.sh <day>
# Creates dayNN/ from template/ (C#, C++, Go skeletons with the shared CLI/bench harness, README skeleton).
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); N=$(day_num "$1"); DST="$ROOT/day$D"
[[ -e "$DST" ]] && { echo "$DST already exists" >&2; exit 1; }
cp -r "$ROOT/template" "$DST"
mv "$DST/csharp/Day__DD__.csproj" "$DST/csharp/Day$D.csproj"
rm -rf "$DST/rust/target" "$DST/python/__pycache__"
grep -rl '__D' "$DST" | xargs sed -i -e "s/__DD__/$D/g" -e "s/__D__/$N/g"
echo "created $DST"
