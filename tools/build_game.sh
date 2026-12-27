#!/bin/bash
# Uebersetzt das Spiel und baut das startbare Programm nach work/build-game. Ergebnis nur lokal, nie weitergeben.
# build_game.sh [Kerne]: nutzt hoechstens so viele CPU-Kerne, ohne Angabe 4. "alle" hebt die Grenze auf.
# Die Zahl der C++-Laeufe sinkt weiter, wenn der freie Speicher nicht reicht (1,5 GB bleiben frei).
set -euo pipefail
cd "$(dirname "$0")/.."
KERNE=${1:-4}; [ "$KERNE" = alle ] && KERNE=$(nproc)
[[ "$KERNE" =~ ^[1-9][0-9]*$ ]] || { echo "Kerne: Zahl ab 1 oder \"alle\""; exit 2; }
[ "$KERNE" -gt "$(nproc)" ] && KERNE=$(nproc)
# Gilt fuer alles, was das Skript startet: nur diese Kerne, und andere Programme haben Vorrang.
taskset -cp "0-$((KERNE - 1))" $$ >/dev/null; renice -n 15 $$ >/dev/null 2>&1 || true
ROOT=$PWD GEN=$PWD/work/rtzp08/generated
CLI="dotnet engine/wiicompiled/translator/src/Translator.Cli/bin/Release/net8.0/Translator.Cli.dll"
tools/patch_aurora.sh
python3 tools/make_region_table.py
$CLI translate-recursive 0x8000403C --project projects/rtzp08/recomp.yml --prune-stale \
  --output-metadata "$GEN/base_translation_output.json" --emit-build-shards "$GEN/build_shards" \
  --native-source-dir "$ROOT/engine/wiicompiled/runtime/src"
$CLI generate-data-init --project projects/rtzp08/recomp.yml
# Erst jetzt messen: der Uebersetzer selbst braucht knapp 3 GB. Etwa 1,2 GB je Lauf.
JOBS=$(awk -v k="$KERNE" '/MemAvailable/{n=int(($2/1048576-1.5)/1.2); print (n < 1 ? 1 : (n > k ? k : n))}' /proc/meminfo)
echo "Gleichzeitige C++-Laeufe: $JOBS"
cmake -S engine/wiicompiled/runtime -B work/build-game -G Ninja -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_COMPILER=clang -DCMAKE_CXX_COMPILER=clang++ \
  -DMKW_AURORA_DIR="$ROOT/ref/aurora-wiicompiled" -DFETCHCONTENT_BASE_DIR="$ROOT/work/deps" \
  -DAURORA_DAWN_PROVIDER=package -DAURORA_SDL3_PROVIDER=vendor \
  -DAURORA_DAWN_PACKAGE_URL_HASH=SHA256=2a4523426ab9b3a8970b4e151c3b005304ad37c2c01bcff80c78fffe486fc768 \
  -DMKW_GENERATED_DIR="$GEN" -DMKW_TRANSLATED_SHARD_MANIFEST="$GEN/build_shards/shards.cmake" \
  -DMKW_TRANSLATED_COMPILE_JOBS="$JOBS" -DMKW_BUILD_PLATFORM_TESTS=OFF
ninja -C work/build-game -k0 -j "$JOBS"
