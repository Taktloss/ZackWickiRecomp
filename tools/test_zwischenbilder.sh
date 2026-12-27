#!/bin/bash
# Auroras eigene Tests der Zwischenbilder (mit unseren Ergänzungen für 30-FPS-Spiele), ohne GoogleTest zu installieren.
# Braucht work/build-game (tools/build_game.sh) wegen der Köpfe von Dawn, fmt und xxHash. Dauert einige Sekunden.
set -euo pipefail
cd "$(dirname "$0")/.."
A=$PWD/ref/aurora-wiicompiled B=$PWD/work/build-game Z=$PWD/work/zwischenbilder
mkdir -p "$Z"
# Gleiche Schalter wie beim Bau der geprüften Datei
ninja -C "$B" -t commands WiiCompiled > "$Z/befehle.txt"
BEFEHL=$(grep -- "-c $A/lib/gx/frame_interpolation.cpp" "$Z/befehle.txt" | sed 's/ -MD -MT .*//')
baue() { eval "$BEFEHL -DGTEST_MAIN_ -DFMT_HEADER_ONLY -DXXH_INLINE_ALL -I$PWD/tools/zwischenbilder -I$A/lib -c $1 -o $Z/$2"; }
baue "$A/lib/gx/frame_interpolation.cpp" quelle.o & P=$!
baue "$A/tests/gx_frame_interpolation_test.cpp" test.o
wait $P
mapfile -t ABSL < <(find -L "$PWD/work/deps" -name 'libabsl_*.a')
"${CXX:-clang++}" "$Z/quelle.o" "$Z/test.o" -Wl,--start-group "${ABSL[@]}" -Wl,--end-group -lpthread -o "$Z/test"
"$Z/test"
