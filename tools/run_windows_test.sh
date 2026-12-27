#!/bin/bash
# Startet die Windows-Fassung (tools/build_windows.sh) unter Wine, ohne Fenster und stumm, in eigener Wine-Umgebung.
# run_windows_test.sh SEK [SEK ...]: Bilder nach so vielen Sekunden in work/test_win/bild_SEK.png, Protokoll lauf.log
# SPIELSTAND=ORDNER: Vorlage aus work/run. WIICOMPILED_INPUT_SCRIPT wie bei tools/run_game.sh
set -eu
cd "$(dirname "$0")/.."
[[ "$*" =~ ^[0-9]+(\ [0-9]+)*$ ]] || { echo "nur ganze Sekunden, zum Beispiel: 10 30"; exit 2; }
export ORT=$PWD/work/test_win TESTORDNER=work/test_win ZEITEN="$*"
[ -f work/build-windows/WiiCompiled.exe ] || { echo "Programm fehlt, zuerst tools/build_windows.sh"; exit 1; }
mkdir -p "$ORT/programm" "$ORT/UserData/nand"; : > "$ORT/portable.txt"
rsync -a --delete work/build-windows/{*.exe,*.dll,dsp_coef.bin,initial_pipeline_cache.db,wii_bootstrap} "$ORT/programm/"
[ -z "${SPIELSTAND:-}" ] || rsync -a --delete "work/run/$SPIELSTAND/" "$ORT/UserData/nand/"
[ -f "$ORT/UserData/Config.toml" ] || cat > "$ORT/UserData/Config.toml" <<T
[video]
widescreen = true
force_aspect = true
vsync = true
window_width = 854
window_height = 480

[network]
enabled = false

[paths]
dvd_root = "Z:$PWD/work/disc"
nand_root = "Z:$ORT/UserData/nand"

[game]
language = "de"
T
# Kein Mono und Gecko nachladen, keine Eintraege im Startmenue des Nutzers, keine Tonausgabe
export WINEPREFIX=$PWD/work/win/prefix WINEDLLOVERRIDES="mscoree,mshtml,winemenubuilder.exe,winepulse.drv,winealsa.drv,wineoss.drv=d" WINEDEBUG=${WINEDEBUG:--all}
export WIICOMPILED_NO_FATAL_POPUP=1 WIICOMPILED_SHADER_WAIT="${WIICOMPILED_SHADER_WAIT-0}"
[ -d "$WINEPREFIX" ] || timeout 60 wineboot -i >/dev/null 2>&1
rm -f "$ORT"/bild_*.png; exec > "$ORT/lauf.log" 2>&1
timeout -k 5 $(( $(printf '%s\n' "$@" | sort -n | tail -1) + 20 )) gamescope --backend headless -W 1280 -H 720 -- bash -c '
  cd "$ORT/programm"; # SDL_AUDIO_DRIVER von aussen kommt im Windows-Programm nicht an (gemessen), deshalb erst in Wine setzen
  wine cmd /c "set SDL_AUDIO_DRIVER=dummy&& WiiCompiled.exe" & P=$!; T=0
  for S in $ZEITEN; do sleep $((S - T)) & S1=$!; T=$S; wait -n $P $S1; kill -0 $P 2>/dev/null || { kill $S1; break; }; gamescopectl screenshot "$ORT/bild_$S.png"; done
  sleep 2; if kill -0 $P 2>/dev/null; then wineserver -k; echo "vom Skript beendet"; else wait $P; echo "Programm endete selbst, Code $?"; fi'
