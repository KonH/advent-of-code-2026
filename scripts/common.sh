#!/usr/bin/env bash
# Shared helpers. Source from other scripts.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
YEAR=2026
UA="github.com/KonH/advent-of-code-2026 by KonH"
export PATH="$HOME/.dotnet:$HOME/.local/bin:$HOME/.cargo/bin:$HOME/.ghcup/bin:$PATH"
export GHCUP_SKIP_UPDATE_CHECK=1
export DOTNET_ROOT="$HOME/.dotnet"   # lets the framework-dependent (JIT) apphost find the runtime
export DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
day_pad() { printf '%02d' "$((10#$1))"; }
day_num() { echo "$((10#$1))"; }
need_session() { [[ -n "${AOC_SESSION:-}" ]] || { echo "AOC_SESSION is not set" >&2; exit 1; }; }
aoc_curl() { need_session; curl -sfS -A "$UA" -H "Cookie: session=$AOC_SESSION" "$@"; }

# Two implementation sets share the inputs and all scripts:
#   baseline  : dayNN/            (idiomatic solutions; the default)
#   optimized : optimized/dayNN/  (maximum run-time optimisation, see optimized/README.md)
# Select the optimized set with a leading --optimized (or -O) argument or AOC_SET=optimized.
if [[ "${1:-}" == "--optimized" || "${1:-}" == "-O" ]]; then export AOC_SET=optimized; shift; fi
AOC_SET="${AOC_SET:-baseline}"
[[ "$AOC_SET" == baseline || "$AOC_SET" == optimized ]] || { echo "AOC_SET must be baseline or optimized" >&2; exit 2; }
export AOC_SET
# day_src <day> / day_out <day>: source directory and build output directory of the current set
day_src() { if [[ $AOC_SET == optimized ]]; then echo "$ROOT/optimized/day$(day_pad "$1")"; else echo "$ROOT/day$(day_pad "$1")"; fi; }
day_out() { if [[ $AOC_SET == optimized ]]; then echo "$ROOT/.bin/optimized/day$(day_pad "$1")"; else echo "$ROOT/.bin/day$(day_pad "$1")"; fi; }

# Print implementation names for a day, in bench/report order:
# csharp (Native AOT), csharp-jit (the same sources, normal JIT build), cpp, go, rust, python, haskell (if present).
# Each is a complete binary with the same CLI.
day_variants() {
  local src v
  src="$(day_src "$1")"
  for v in csharp cpp go rust python haskell; do
    [[ -d "$src/$v" ]] || continue
    printf '%s\n' "$v"
    # csharp-jit has no directory of its own: it is the same project built without Native AOT
    [[ "$v" == csharp ]] && printf '%s\n' csharp-jit
  done
  return 0
}
