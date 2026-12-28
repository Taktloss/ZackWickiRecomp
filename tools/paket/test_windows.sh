#!/bin/bash
# Erster Start des Windows-Pakets unter Wine, ohne Fenster und stumm, in eigener Wine-Umgebung. Braucht etwa 3 min.
# test_windows.sh <Disc-Datei> [SEK nach dem Bauen]: Bilder und lauf.log in work/test_winpaket
set -eu
cd "$(dirname "$0")/../.."
export WARTEN=${2:-25} ORT=$PWD/work/test_winpaket; QUELLE=$(realpath "$1") DAUER=${DAUER:-400}; export DAUER
exec 9> work/win/test.sperre; flock -n 9 || { echo "Es läuft schon ein Windows-Test"; exit 1; }
rm -rf "$ORT"; mkdir -p "$ORT"
export DISC="$ORT/disc.${1##*.}"; ln "$QUELLE" "$DISC"  # cmd zerlegt Namen mit &
 unzip -q work/paket/ZackWiki-Windows.zip -d "$ORT/Neuer Ordner ä"
export WINEPREFIX=$PWD/work/win/prefix WINEDLLOVERRIDES="mshtml,winemenubuilder.exe,winepulse.drv,winealsa.drv,wineoss.drv=d" WINEDEBUG=-all
export WIICOMPILED_NO_FATAL_POPUP=1 WIICOMPILED_SHADER_WAIT=0
[ -d "$WINEPREFIX" ] || timeout 60 wineboot -i >/dev/null 2>&1
exec > "$ORT/lauf.log" 2>&1
timeout -k 5 $((DAUER + WARTEN + 60)) gamescope --backend headless -W 1280 -H 800 -- bash -c '
  cd "$ORT/Neuer Ordner ä/ZackWiki"; ZIEL="$ORT/Spiel ü"
  wine cmd /c "set SDL_AUDIO_DRIVER=dummy&& set ZACKWIKI_ORDNER=Z:${ZIEL//\//\\}&& ZackWiki.exe Z:${DISC//\//\\}" & P=$!
  A=$SECONDS; sleep 12; gamescopectl screenshot "$ORT/a_bauen.png"
  while kill -0 $P 2>/dev/null && [ ! -e "$ZIEL/spiel/fassung.txt" ] && [ $((SECONDS - A)) -lt $DAUER ]; do sleep 1; done
  echo "gebaut nach $((SECONDS - A)) s"; sleep "$WARTEN"; gamescopectl screenshot "$ORT/b_spiel.png"; sleep 2
  if kill -0 $P 2>/dev/null; then wineserver -k; echo "vom Skript beendet"; else wait $P; echo "Programm endete selbst, Code $?"; fi'
