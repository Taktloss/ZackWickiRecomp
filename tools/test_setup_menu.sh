#!/bin/bash
# Bedient das Setup-Menue ohne Fenster und Spiel (Pfeiltasten und Steuerkreuz), wenige Sekunden. Braucht work/deps/imgui-src.
set -euo pipefail
cd "$(dirname "$0")/.."
R=engine/wiicompiled/runtime; I=work/deps/imgui-src; O=work/navtest/o; mkdir -p $O
for f in imgui imgui_draw imgui_tables imgui_widgets; do
  [ $O/$f.o -nt $I/$f.cpp ] || taskset -c 0-3 nice -n 15 clang++ -O1 -I$I -c $I/$f.cpp -o $O/$f.o &
done; wait
taskset -c 0-3 nice -n 15 clang++ -std=c++20 -O1 -I$I -I$R/include -I$R/third_party/toml11 -I$R/src -Iref/aurora-wiicompiled/include \
  $R/tests/setup_menu_tests.cpp $R/src/setup_menu.cpp $O/*.o -o work/navtest/setup_menu_tests
timeout 20 work/navtest/setup_menu_tests
