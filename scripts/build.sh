#!/usr/bin/env bash
# Usage: scripts/build.sh <day>
# Release builds of every implementation listed by day_variants into .bin/dayNN/<variant>/dayNN
#   csharp     : dotnet publish with Native AOT (PublishAot=true in the csproj)
#   csharp-jit : same project, PublishAot=false: framework-dependent Release build run by the JIT (tiered, PGO defaults)
#   C++     : CMake Release (-O3, C++23), g++
#   Go / go-*: go build (default gc optimizations)
#   rust       : cargo build --release (opt-level 3), target dir in .bin
#   python     : no compilation; main.py is installed as an executable script `dayNN` (shebang /usr/bin/python3)
#                next to solution.py, and the bytecode is precompiled
#   haskell    : ghc -O2 --make (only GHC boot packages: base, containers, array, deepseq)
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
      rm -rf "$SRC/csharp/obj"
      dotnet publish "$SRC/csharp" -c Release -r linux-x64 -o "$OUT/csharp" --nologo -v quiet
      rm -rf "$SRC/csharp/obj"
      ;;
    csharp-jit)
      echo "== C# (JIT, framework-dependent)"
      # the AOT and non-AOT restores must not share obj/ (project.assets.json differs)
      rm -rf "$SRC/csharp/obj"
      dotnet publish "$SRC/csharp" -c Release -o "$OUT/csharp-jit" --nologo -v quiet \
        -p:PublishAot=false -p:SelfContained=false
      rm -rf "$SRC/csharp/obj"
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
    rust)
      echo "== Rust"
      cargo build --release --quiet --manifest-path "$SRC/rust/Cargo.toml" --target-dir "$OUT/rust-target"
      cp "$OUT/rust-target/release/day$D" "$OUT/rust/day$D"
      ;;
    python)
      echo "== Python ($(python3 -c 'import platform; print(platform.python_version())'))"
      rm -rf "$OUT/python"; mkdir -p "$OUT/python"
      cp "$SRC/python/"*.py "$OUT/python/"
      { echo '#!/usr/bin/python3'; tail -n +2 "$SRC/python/main.py"; } > "$OUT/python/day$D"
      chmod +x "$OUT/python/day$D"
      python3 -m compileall -q "$OUT/python" >/dev/null
      ;;
    haskell)
      echo "== Haskell (GHC $(ghc --numeric-version))"
      ghc -O2 --make -v0 -outputdir "$OUT/haskell-obj" -i"$SRC/haskell" -o "$OUT/haskell/day$D" "$SRC/haskell/Main.hs"
      ;;
    *)
      echo "unknown variant $v" >&2; exit 1
      ;;
  esac
  built+=("$OUT/$v/day$D")
done
ls -la "${built[@]}"
