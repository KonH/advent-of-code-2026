#!/usr/bin/env bash
# Usage: scripts/build.sh [--optimized] <day>
# Release builds of every implementation listed by day_variants into .bin/dayNN/<variant>/dayNN
# (optimized set: optimized/dayNN -> .bin/optimized/dayNN). Optimisation flags live next to the sources
# (CMakeLists.txt, *.csproj, Cargo.toml + .cargo/config.toml, OPTIONS_GHC pragmas); an optional
# <variant>/build.env is sourced (in a subshell) before building that variant, e.g. GOAMD64=v3, GOEXPERIMENT=simd,
# GHC_FLAGS, PY_FLAGS (interpreter flags written into the Python launcher's shebang).
# C++ with a file cpp/pgo (optimized set) is built twice: instrumented (-fprofile-generate), run on the input
# with --bench, then rebuilt with -fprofile-use (gcc profile-guided optimisation; the .gcda files stay in .bin).
#   csharp     : dotnet publish with Native AOT (PublishAot=true in the csproj)
#   csharp-jit : same project, PublishAot=false: framework-dependent Release build run by the JIT (tiered, PGO defaults)
#   C++     : CMake Release (-O3, C++23), g++
#   Go         : go build (default gc optimizations)
#   rust       : cargo build --release (opt-level 3), target dir in .bin
#   python     : no compilation; main.py is installed as an executable script `dayNN` (shebang /usr/bin/python3)
#                next to solution.py, and the bytecode is precompiled
#   haskell    : ghc -O2 --make (only GHC boot packages: base, containers, array, deepseq)
source "$(dirname "$0")/common.sh"
D=$(day_pad "$1"); SRC="$(day_src "$1")"; OUT="$(day_out "$1")"
mapfile -t VARIANTS < <(day_variants "$1")
[[ ${#VARIANTS[@]} -gt 0 ]] || { echo "no implementations in $SRC" >&2; exit 1; }
built=()
for v in "${VARIANTS[@]}"; do
  mkdir -p "$OUT/$v"
  (
  dir="$SRC/${v%-jit}"
  if [[ -f "$dir/build.env" ]]; then set -a; source "$dir/build.env"; set +a; fi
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
      if [[ -f "$SRC/cpp/pgo" ]]; then
        echo "   (profile-guided: instrumented build, training run on the input, final build)"
        rm -rf "$OUT/cpp-pgo"; mkdir -p "$OUT/cpp-pgo"
        cmake -S "$SRC/cpp" -B "$OUT/cpp-cmake-gen" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ \
          -DPGO_FLAGS="-fprofile-generate -fprofile-update=single -fprofile-dir=$OUT/cpp-pgo" >/dev/null
        cmake --build "$OUT/cpp-cmake-gen" -j >/dev/null
        "$OUT/cpp-cmake-gen/day$D" "$ROOT/inputs/day$D.txt" --bench 300 >/dev/null
        rm -rf "$OUT/cpp-cmake"
        cmake -S "$SRC/cpp" -B "$OUT/cpp-cmake" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ \
          -DPGO_FLAGS="-fprofile-use -fprofile-correction -Wno-missing-profile -fprofile-dir=$OUT/cpp-pgo" >/dev/null
      else
        cmake -S "$SRC/cpp" -B "$OUT/cpp-cmake" -DCMAKE_BUILD_TYPE=Release -DCMAKE_CXX_COMPILER=g++ >/dev/null
      fi
      cmake --build "$OUT/cpp-cmake" -j >/dev/null
      cp "$OUT/cpp-cmake/day$D" "$OUT/cpp/day$D"
      ;;
    go)
      echo "== Go${GOAMD64:+ (GOAMD64=$GOAMD64)}${GOEXPERIMENT:+ (GOEXPERIMENT=$GOEXPERIMENT)}"
      (cd "$SRC/go" && go build -trimpath -o "$OUT/go/day$D" .)
      ;;
    rust)
      echo "== Rust"
      # run from the crate directory so that a crate-local .cargo/config.toml (e.g. target-cpu=native) applies
      (cd "$SRC/rust" && cargo build --release --quiet --target-dir "$OUT/rust-target")
      cp "$OUT/rust-target/release/day$D" "$OUT/rust/day$D"
      ;;
    python)
      echo "== Python ($(python3 -c 'import platform; print(platform.python_version())'))${PY_FLAGS:+ flags $PY_FLAGS}"
      rm -rf "$OUT/python"; mkdir -p "$OUT/python"
      cp "$SRC/python/"*.py "$OUT/python/"
      { echo "#!/usr/bin/python3${PY_FLAGS:+ $PY_FLAGS}"; tail -n +2 "$SRC/python/main.py"; } > "$OUT/python/day$D"
      chmod +x "$OUT/python/day$D"
      python3 -m compileall -q "$OUT/python" >/dev/null
      ;;
    haskell)
      echo "== Haskell (GHC $(ghc --numeric-version))${GHC_FLAGS:+ flags $GHC_FLAGS}"
      # shellcheck disable=SC2086
      ghc -O2 ${GHC_FLAGS:-} --make -v0 -outputdir "$OUT/haskell-obj" -i"$SRC/haskell" -o "$OUT/haskell/day$D" "$SRC/haskell/Main.hs"
      ;;
    *)
      echo "unknown variant $v" >&2; exit 1
      ;;
  esac
  )
  built+=("$OUT/$v/day$D")
done
ls -la "${built[@]}"
