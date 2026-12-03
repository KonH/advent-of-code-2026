#!/usr/bin/env bash
# Usage: scripts/build.sh <day>
# Release builds of all three implementations into .bin/dayNN/{csharp,cpp,go}/dayNN
#   C#  : dotnet publish with Native AOT (PublishAot=true in the csproj)
#   C++ : CMake Release (-O3, C++23), g++
#   Go  : go build (default gc optimizations)
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); SRC="$ROOT/day$D"; OUT="$ROOT/.bin/day$D"
mkdir -p "$OUT"/{csharp,cpp,go}
echo "== C# (Native AOT)"
dotnet publish "$SRC/csharp" -c Release -r linux-x64 -o "$OUT/csharp" --nologo -v quiet
echo "== C++"
cmake -S "$SRC/cpp" -B "$OUT/cpp-cmake" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ >/dev/null
cmake --build "$OUT/cpp-cmake" -j >/dev/null
cp "$OUT/cpp-cmake/day$D" "$OUT/cpp/day$D"
echo "== Go"
(cd "$SRC/go" && go build -trimpath -o "$OUT/go/day$D" .)
ls -la "$OUT"/{csharp,cpp,go}/day$D
