#!/usr/bin/env bash
# Usage: scripts/fetch.sh <day>
# Downloads the puzzle page to .private/dayNN.html (refreshed every call, it changes after part 1)
# and the input to inputs/dayNN.txt (cached: downloaded only once). Both are git-ignored.
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); N=$(day_num "$1")
mkdir -p "$ROOT/inputs" "$ROOT/.private"
aoc_curl "https://adventofcode.com/$YEAR/day/$N" -o "$ROOT/.private/day$D.html"
if [[ ! -s "$ROOT/inputs/day$D.txt" ]]; then
  aoc_curl "https://adventofcode.com/$YEAR/day/$N/input" -o "$ROOT/inputs/day$D.txt"
fi
python3 "$ROOT/scripts/puzzle_status.py" "$ROOT/.private/day$D.html"
