#!/bin/bash
# Bedient das Setup-Menue ohne Fenster und Spiel (Tasten, Gamepad, Maus), wenige Sekunden. Braucht work/deps/imgui-src.
# test_setup_menu.sh bilder: malt stattdessen beide Designs nach work/navtest/bild (Bilder von der eigenen Disc in work/disc)
set -euo pipefail
cd "$(dirname "$0")/.."
R=engine/wiicompiled/runtime; I=work/deps/imgui-src; O=work/navtest/o; mkdir -p $O
for f in imgui imgui_draw imgui_tables imgui_widgets; do
  [ $O/$f.o -nt $I/$f.cpp ] || taskset -c 0-3 nice -n 15 clang++ -O1 -I$I -c $I/$f.cpp -o $O/$f.o &
done; wait
taskset -c 0-3 nice -n 15 clang++ -std=c++20 -O1 -I$I -I$R/include -I$R/third_party/toml11 -I$R/src -Iref/aurora-wiicompiled/include \
  $R/tests/setup_menu_tests.cpp $R/src/setup_menu.cpp $R/src/control_hint.cpp $O/*.o -o work/navtest/setup_menu_tests
if [ "${1:-}" = bilder ]; then
  H=$PWD/work/navtest/heim; B=$PWD/work/navtest/bild; mkdir -p "$H/WiiCompiled" "$B"
  printf '[paths]\ndvd_root = "%s"\n' "$PWD/work/disc" > "$H/WiiCompiled/Config.toml"
  XDG_DATA_HOME=$H timeout 60 work/navtest/setup_menu_tests "$B"
  for f in "$B"/*.ppm; do magick "$f" "${f%.ppm}.png"; rm "$f"; done
  exit
fi
timeout 60 work/navtest/setup_menu_tests
