#!/bin/bash
# Baut die Windows-Fassung unter Linux nach work/build-windows. Ergebnis nur lokal, nie weitergeben.
# Vorher tools/build_game.sh (uebersetzt das Spiel, holt die Quellen nach work/deps).
# Braucht ausgepackt, geprueft mit SHA-256:
#   work/win/llvm  llvm-mingw-20260616-ucrt-ubuntu-22.04-x86_64.tar.xz (github.com/mstorsjo/llvm-mingw)
#                  534b92e067b22a6b4441f48ae9240a3341b17825d04d577eab0cf85c44b4deda
#   work/win/dawn  dawn-windows-amd64.tar.gz v20260807.225922 (github.com/encounter/dawn)
#                  42a7a295c87b2e8a36312e2f84a5823aac63325e8e1d271bc7ced6f83bfb075f
# build_windows.sh [Kerne], ohne Angabe 4. Laedt selbst nichts herunter.
set -euo pipefail
cd "$(dirname "$0")/.."
KERNE=${1:-4} ROOT=$PWD GEN=$PWD/work/rtzp08/generated LLVM=$PWD/work/win/llvm/bin
[ -x "$LLVM/x86_64-w64-mingw32-clang++" ] && [ -d work/win/dawn/lib ] || { echo "work/win fehlt, siehe Dateikopf"; exit 1; }
taskset -cp "0-$((KERNE - 1))" $$ >/dev/null; renice -n 15 $$ >/dev/null 2>&1 || true
JOBS=$(awk -v k="$KERNE" '/MemAvailable/{n=int(($2/1048576-1.5)/1.2); print (n < 1 ? 1 : (n > k ? k : n))}' /proc/meminfo)
QUELLEN=()
for d in work/deps/*-src; do n=$(basename "$d" -src); [ "$n" = dawn_prebuilt ] || QUELLEN+=("-DFETCHCONTENT_SOURCE_DIR_${n^^}=$ROOT/$d"); done
# Aurora schreibt <Windows.h>, unter Linux heisst die Datei windows.h.
mkdir -p work/win/include; echo '#include <windows.h>' > work/win/include/Windows.h
cmake -S engine/wiicompiled/runtime -B work/build-windows -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=AMD64 \
  -DCMAKE_C_COMPILER="$LLVM/x86_64-w64-mingw32-clang" -DCMAKE_CXX_COMPILER="$LLVM/x86_64-w64-mingw32-clang++" \
  -DCMAKE_C_FLAGS="-I$ROOT/work/win/include" -DCMAKE_CXX_FLAGS="-I$ROOT/work/win/include" \
  -DCMAKE_RC_COMPILER="$LLVM/x86_64-w64-mingw32-windres" \
  -DCMAKE_FIND_ROOT_PATH="$ROOT/work/win/llvm/x86_64-w64-mingw32;$ROOT/work" \
  -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY \
  -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY \
  -DMKW_AURORA_DIR="$ROOT/ref/aurora-wiicompiled" -DFETCHCONTENT_BASE_DIR="$ROOT/work/deps-windows" \
  -DFETCHCONTENT_FULLY_DISCONNECTED=ON "${QUELLEN[@]}" -DFETCHCONTENT_SOURCE_DIR_DAWN_PREBUILT="$ROOT/work/win/dawn" \
  -DAURORA_DAWN_PROVIDER=package -DAURORA_SDL3_PROVIDER=vendor \
  -DAURORA_SDL3_LIBUSB=OFF `# nur fuer den GameCube-Adapter, sonst ein weiterer Download` \
  -DMKW_GENERATED_DIR="$GEN" -DMKW_TRANSLATED_SHARD_MANIFEST="$GEN/build_shards/shards.cmake" \
  -DMKW_TRANSLATED_COMPILE_JOBS="$JOBS" -DMKW_BUILD_PLATFORM_TESTS=OFF
[ "${NUR_EINRICHTEN:-}" ] || ninja -C work/build-windows -k0 -j "$JOBS"
