#!/usr/bin/env bash
# Usage: scripts/test.sh <day>
# Runs each language's unit tests (examples described in the puzzle).
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); SRC="$ROOT/day$D"; OUT="$ROOT/.bin/day$D"
echo "== Go tests";  (cd "$SRC/go" && go test ./...)
echo "== C++ tests"; "$OUT/cpp/day$D" --self-test
echo "== C# tests";  "$OUT/csharp/day$D" --self-test
