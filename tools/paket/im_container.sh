#!/bin/bash
# Teil von linux.sh, laeuft im Baucontainer: Laufzeit, Bibliotheken und Startfenster gegen glibc 2.35 bauen
set -euo pipefail
KERNE=$1 ROOT=$PWD B=$PWD/work/paket/build D=$PWD/work/paket/deps O=$PWD/work/paket/starter
export PATH=/llvm/bin:$PATH
mkdir -p "$O"
PFAD="-ffile-prefix-map=$ROOT=zackwiki" # sonst stehen Benutzername und Ordner dieses Rechners in den Programmen
clang -O2 -c tools/paket/glibc_bruecke.c -o work/paket/glibc_bruecke.o
cmake -S engine/wiicompiled/runtime -B "$B" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=/llvm/bin/clang -DCMAKE_CXX_COMPILER=/llvm/bin/clang++ \
  -DCMAKE_C_FLAGS="$PFAD" -DCMAKE_CXX_FLAGS="$PFAD" -DCMAKE_ASM_FLAGS="$PFAD" -DCMAKE_LINKER_TYPE=LLD -DCMAKE_AR=/llvm/bin/llvm-ar -DCMAKE_RANLIB=/llvm/bin/llvm-ranlib \
  -DCMAKE_EXE_LINKER_FLAGS="-static-libstdc++ -static-libgcc $ROOT/work/paket/glibc_bruecke.o" \
  -DMKW_AURORA_DIR="$ROOT/ref/aurora-wiicompiled" -DFETCHCONTENT_BASE_DIR="$D" -DFETCHCONTENT_FULLY_DISCONNECTED=ON \
  -DAURORA_DAWN_PROVIDER=package -DAURORA_SDL3_PROVIDER=vendor -DBUILD_SHARED_LIBS=OFF -DZLIB_BUILD_SHARED=OFF \
  -DMKW_GENERATED_DIR="$ROOT/work/rtzp08/generated" -DMKW_TRANSLATED_SHARD_MANIFEST="$ROOT/work/rtzp08/generated/build_shards/shards.cmake" \
  -DMKW_TRANSLATED_PGO=OFF `# das Profil stammt aus Mario Kart Wii und nuetzt hier nichts` \
  -DMKW_TRANSLATED_COMPILE_JOBS="$KERNE" -DMKW_BUILD_PLATFORM_TESTS=OFF
ninja -C "$B" -k0 -j "$KERNE" -d keepdepfile
I=$D/imgui-src
for f in "$I"/imgui{,_draw,_tables,_widgets}.cpp "$I"/backends/imgui_impl_sdl{3,renderer3}.cpp; do
  o=$O/$(basename "$f" .cpp).o
  [ "$o" -nt "$f" ] || clang++ "$PFAD" -std=c++20 -O2 -I"$I" -I"$D/sdl-src/include" -c "$f" -o "$o" &
done
wait
clang++ "$PFAD" -std=c++20 -O2 -Wall -Wextra -Wno-unused-const-variable -I"$I" -I"$I/backends" -I"$D/sdl-src/include" -Iengine/wiicompiled/runtime/src tools/paket/starter/starter.cpp \
  "$O"/imgui*.o work/paket/glibc_bruecke.o "$D/sdl-build/libSDL3.a" -static-libstdc++ -static-libgcc -fuse-ld=lld -pthread -lm -ldl -lrt -s -o "$O/start"
