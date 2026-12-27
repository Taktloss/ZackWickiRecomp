#!/bin/bash
# Startet das Spiel ohne Fenster und schreibt nach SEK Sekunden (sonst 8) die Aufrufketten aller Threads
# nach work/run/stack.txt (GDB_EXTRA=Datei mit weiteren gdb-Befehlen, Spielspeicher ab 0x100000000000); gezeigt werden die mit Spiel- oder Ersatzfunktionen.
cd "$(dirname "$0")/.."
S=${1:-8}
rm -f work/test/pid; tools/run_game.sh foto $((S + 40)) & R=$!
# Nur der eigene Lauf: Prozessnummer aus work/test/pid, und er muss das Programm dieses Ordners sein
# (am Namen allein war schon einmal das Spiel eines anderen Projekts getroffen und beendet worden).
sleep "$S"; P=$(cat work/test/pid 2>/dev/null)
[ -n "$P" ] && [ "$(readlink "/proc/$P/exe")" = "$PWD/work/build-game/WiiCompiled" ] || { echo "Spiel laeuft nicht mehr, siehe work/test/lauf.log"; exit 1; }
taskset -c 0-3 timeout 35 gdb -p "$P" -batch -ex 'set pagination off' -ex 'thread apply all bt 30' ${GDB_EXTRA:+-x "$GDB_EXTRA"} > work/run/stack.txt 2>&1 </dev/null
kill -9 "$P" 2>/dev/null; wait $R
awk '/^Thread/{n=0; t=$0} /^#/{ if(!n++) print "--",substr(t,1,60); print substr($0,1,150)}' work/run/stack.txt | grep -B3 -A26 -E 'func_|_HLE|fn_' | head -${ZEILEN:-90}
