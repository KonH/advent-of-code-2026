#!/usr/bin/env bash
# Usage: scripts/test.sh [--optimized] <day>
# Runs each language's unit tests (examples described in the puzzle).
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); SRC="$(day_src "$1")"; OUT="$(day_out "$1")"
mapfile -t VARIANTS < <(day_variants "$1")
for v in "${VARIANTS[@]}"; do
  (
  dir="$SRC/${v%-jit}"
  if [[ -f "$dir/build.env" ]]; then set -a; source "$dir/build.env"; set +a; fi
  case "$v" in
    go)      echo "== Go tests"; (cd "$SRC/go" && go test ./...) ;;
    cpp)     echo "== C++ tests"; "$OUT/cpp/day$D" --self-test ;;
    csharp|csharp-jit) echo "== C# tests ($v)"; "$OUT/$v/day$D" --self-test ;;
    rust)    echo "== Rust tests";   (cd "$SRC/rust" && cargo test --release --quiet --target-dir "$OUT/rust-target") ;;
    python)  echo "== Python tests"; (cd "$SRC/python" && PYTHONDONTWRITEBYTECODE=1 python3 -m unittest -q) ;;
    haskell) echo "== Haskell tests"; "$OUT/haskell/day$D" --self-test ;;
    *)       echo "unknown variant $v" >&2; exit 1 ;;
  esac
  )
done
