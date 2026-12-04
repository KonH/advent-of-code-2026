#!/usr/bin/env bash
# Usage: scripts/test.sh <day>
# Runs each language's (and any extra variant's) unit tests (examples described in the puzzle).
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); SRC="$ROOT/day$D"; OUT="$ROOT/.bin/day$D"
mapfile -t VARIANTS < <(day_variants "$1")
for v in "${VARIANTS[@]}"; do
  case "$v" in
    go|go-*) echo "== Go tests ($v)"; (cd "$SRC/$v" && go test ./...) ;;
    cpp)     echo "== C++ tests"; "$OUT/cpp/day$D" --self-test ;;
    csharp|csharp-jit) echo "== C# tests ($v)"; "$OUT/$v/day$D" --self-test ;;
    *)       echo "unknown variant $v" >&2; exit 1 ;;
  esac
done
