#!/usr/bin/env bash
# Shared helpers. Source from other scripts.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
YEAR=2026
UA="github.com/KonH/advent-of-code-2026 by KonH"
export PATH="$HOME/.dotnet:$HOME/.local/bin:$PATH"
export DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_NOLOGO=1
day_pad() { printf '%02d' "$((10#$1))"; }
day_num() { echo "$((10#$1))"; }
need_session() { [[ -n "${AOC_SESSION:-}" ]] || { echo "AOC_SESSION is not set" >&2; exit 1; }; }
aoc_curl() { need_session; curl -sfS -A "$UA" -H "Cookie: session=$AOC_SESSION" "$@"; }
