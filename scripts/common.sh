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

# Print implementation directory names for a day, in bench/report order:
# csharp (Native AOT), csharp-jit (the same sources, normal JIT build), cpp, go, rust, python, haskell (if present), then any extra Go packages in go-* directories
# (e.g. go-fast). Each such directory is a complete binary with the same CLI.
day_variants() {
  local src="$ROOT/day$(day_pad "$1")" v
  for v in csharp cpp go rust python haskell; do
    [[ -d "$src/$v" ]] || continue
    printf '%s\n' "$v"
    # csharp-jit has no directory of its own: it is the same project built without Native AOT
    [[ "$v" == csharp ]] && printf '%s\n' csharp-jit
  done
  local d
  for d in "$src"/go-*; do
    [[ -d "$d" && -f "$d/go.mod" ]] && printf '%s\n' "$(basename "$d")"
  done
  return 0
}
