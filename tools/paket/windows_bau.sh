#!/bin/bash
# Teil von windows.sh: Laufzeit, Bibliotheken und Startfenster fuer Windows unter Linux bauen. windows_bau.sh <llvm-mingw fuer Linux> [Kerne]
set -euo pipefail
LLVM=$1/bin KERNE=${2:-4} ROOT=$PWD B=$PWD/work/paket/build-win D=$PWD/work/paket/deps O=$PWD/work/paket/starter-win
PFAD="-ffile-prefix-map=$ROOT=zackwiki -ffile-prefix-map=$1=llvm-mingw" # sonst stehen Benutzername und Ordner dieses Rechners in den Programmen
mkdir -p "$O" work/win/include; echo '#include <windows.h>' > work/win/include/Windows.h
QUELLEN=(); for d in "$D"/*-src; do n=$(basename "$d" -src); [ "$n" = dawn_prebuilt ] || QUELLEN+=("-DFETCHCONTENT_SOURCE_DIR_${n^^}=$d"); done
cmake -S engine/wiicompiled/runtime -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=AMD64 \
  -DCMAKE_C_COMPILER="$LLVM/x86_64-w64-mingw32-clang" -DCMAKE_CXX_COMPILER="$LLVM/x86_64-w64-mingw32-clang++" -DCMAKE_RC_COMPILER="$LLVM/x86_64-w64-mingw32-windres" \
  -DCMAKE_C_FLAGS="$PFAD -I$ROOT/work/win/include" -DCMAKE_CXX_FLAGS="$PFAD -I$ROOT/work/win/include" -DCMAKE_ASM_FLAGS="$PFAD" -DCMAKE_EXE_LINKER_FLAGS=-static \
  -DCMAKE_FIND_ROOT_PATH="$1/x86_64-w64-mingw32;$ROOT/work" -DCMAKE_FIND_ROOT_PATH_MODE_PROGRAM=NEVER \
  -DCMAKE_FIND_ROOT_PATH_MODE_LIBRARY=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_INCLUDE=ONLY -DCMAKE_FIND_ROOT_PATH_MODE_PACKAGE=ONLY \
  -DMKW_AURORA_DIR="$ROOT/ref/aurora-wiicompiled" -DFETCHCONTENT_BASE_DIR="$ROOT/work/paket/deps-win" -DFETCHCONTENT_FULLY_DISCONNECTED=ON "${QUELLEN[@]}" \
  -DFETCHCONTENT_SOURCE_DIR_DAWN_PREBUILT="$ROOT/work/win/dawn" -DAURORA_DAWN_PROVIDER=package -DAURORA_SDL3_PROVIDER=vendor -DAURORA_SDL3_LIBUSB=OFF \
  -DBUILD_SHARED_LIBS=OFF -DZLIB_BUILD_SHARED=OFF -DMKW_TRANSLATED_PGO=OFF \
  -DMKW_GENERATED_DIR="$ROOT/work/rtzp08/generated" -DMKW_TRANSLATED_SHARD_MANIFEST="$ROOT/work/rtzp08/generated/build_shards/shards.cmake" \
  -DMKW_TRANSLATED_COMPILE_JOBS="$KERNE" -DMKW_BUILD_PLATFORM_TESTS=OFF
ninja -C "$B" -k0 -j "$KERNE" -d keepdepfile
I=$D/imgui-src CXX=("$LLVM/x86_64-w64-mingw32-clang++" $PFAD -std=c++20 -O2 -I"$I" -I"$I/backends" -I"$D/sdl-src/include")
for f in "$I"/imgui{,_draw,_tables,_widgets}.cpp "$I"/backends/imgui_impl_sdl{3,renderer3}.cpp; do
  o=$O/$(basename "$f" .cpp).o
  [ "$o" -nt "$f" ] || "${CXX[@]}" -c "$f" -o "$o" &
done
wait
"$LLVM/x86_64-w64-mingw32-windres" -I engine/wiicompiled/runtime/resources engine/wiicompiled/runtime/resources/WiiCompiled.rc -O coff -o "$O/symbol.res"
"${CXX[@]}" -Wall -Wextra -Wno-unused-const-variable -Iengine/wiicompiled/runtime/src tools/paket/starter/starter.cpp "$O"/imgui*.o "$O/symbol.res" \
  "$ROOT/work/paket/deps-win/sdl-build/libSDL3.dll.a" -static -mwindows -s -o "$O/start.exe"
