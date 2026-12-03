#!/usr/bin/env bash
# Usage: scripts/build.sh <day>
# Release builds of every implementation listed by day_variants into .bin/dayNN/<variant>/dayNN
#   C#      : dotnet publish with Native AOT (PublishAot=true in the csproj)
#   C++     : CMake Release (-O3, C++23), g++
#   Go / go-*: go build (default gc optimizations)
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); SRC="$ROOT/day$D"; OUT="$ROOT/.bin/day$D"
mapfile -t VARIANTS < <(day_variants "$1")
[[ ${#VARIANTS[@]} -gt 0 ]] || { echo "no implementations in $SRC" >&2; exit 1; }
built=()
for v in "${VARIANTS[@]}"; do
  mkdir -p "$OUT/$v"
  case "$v" in
    csharp)
      echo "== C# (Native AOT)"
      dotnet publish "$SRC/csharp" -c Release -r linux-x64 -o "$OUT/csharp" --nologo -v quiet
      ;;
    cpp)
      echo "== C++"
      cmake -S "$SRC/cpp" -B "$OUT/cpp-cmake" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ >/dev/null
      cmake --build "$OUT/cpp-cmake" -j >/dev/null
      cp "$OUT/cpp-cmake/day$D" "$OUT/cpp/day$D"
      ;;
    go|go-*)
      echo "== Go ($v)"
      (cd "$SRC/$v" && go build -trimpath -o "$OUT/$v/day$D" .)
      ;;
    *)
      echo "unknown variant $v" >&2; exit 1
      ;;
  esac
  built+=("$OUT/$v/day$D")
done
ls -la "${built[@]}"
