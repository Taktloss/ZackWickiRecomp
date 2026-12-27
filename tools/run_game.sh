#!/bin/bash
# Startet das gebaute Spiel. Einstellungen, NAND und Protokolle liegen in work/run, nicht im Benutzerordner.
# run_game.sh [Sekunden, nach denen es beendet wird]; Ausgabe zusaetzlich in work/run/letzter_lauf.log
# PROGRAMMORDNER=ORDNER: anderes gebautes Programm als work/build-game
# run_game.sh foto SEK [SEK ...]: ohne Fenster (gamescope) und stumm, Bilder nach SEK Sekunden in work/run/bild_SEK.png
#   Eigener Ordner work/test mit leerem Speicher; der Spielstand in work/run/nand
#   bleibt unberuehrt. Ausgabe in work/test/lauf.log, Prozessnummer in work/test/pid
#   TESTORDNER=work/test_NAME: mehrere Laeufe nebeneinander, Bilder und Protokoll liegen dann alle in diesem Ordner
#   SPIELSTAND=ORDNER: Speicherstand als Vorlage (Ordner in work/run); SPIELSTAND=behalten: der vom letzten Lauf dieses Testordners
#   VORSPULEN=SEK: bis zu dieser Spielsekunde schneller (TEMPO, sonst 4), Bilder und Tastenplan zaehlen weiter in Spielsekunden
cd "$(dirname "$0")/.."
HEIM=$PWD/work/run
ORDNER=${TESTORDNER:-work/test}
[[ "$ORDNER" =~ ^work/test[A-Za-z0-9_]*$ ]] || { echo "TESTORDNER: nur work/test…"; exit 2; }
[ "${1:-}" = foto ] && HEIM=$PWD/$ORDNER
D=$HEIM/WiiCompiled; mkdir -p "$D"
[ -f "$D/Config.toml" ] || cat > "$D/Config.toml" <<T
[video]
widescreen = true
force_aspect = true
vsync = true

[network]
enabled = false

[paths]
dvd_root = "$PWD/work/disc"
nand_root = "$HEIM/nand"
T
# Kopierte Einstellungen eines anderen Laufs duerfen nicht dessen Speicherstand benutzen
grep -qxF "nand_root = \"$HEIM/nand\"" "$D/Config.toml" || sed -i "s|^nand_root = .*|nand_root = \"$HEIM/nand\"|" "$D/Config.toml"
# Der ganze Ordner wurde verschoben: die Disc liegt jetzt hier
ALT=$(sed -n 's/^dvd_root = "\(.*\)"$/\1/p' "$D/Config.toml" | head -1)
[ -d "$ALT/files" ] || [ ! -d work/disc/files ] || sed -i "s|^dvd_root = .*|dvd_root = \"$PWD/work/disc\"|" "$D/Config.toml"
mkdir -p "$HEIM/nand" work/run
# Absturzberichte enthalten den Spielspeicher (je etwa 150 MB): nur die letzten vier behalten
ls -1dt "$D"/Logs/base_* 2>/dev/null | tail -n +5 | xargs -r -d '\n' rm -rf --
export XDG_DATA_HOME=$HEIM
# Mods: beim Spielen aus work/mods, im Testlauf nur, was MODS=ORDNER nennt
[ "${1:-}" = foto ] && MODS=${MODS:-$HEIM/WiiCompiled/mods}
export WIICOMPILED_MODS=$(realpath -m "${MODS:-work/mods}")
EXE=$(find "${PROGRAMMORDNER:-work/build-game}" -maxdepth 2 -type f -name WiiCompiled -perm -u+x | head -1)
[ -n "$EXE" ] || { echo "Programm fehlt, zuerst tools/build_game.sh"; exit 1; }
if [ "${1:-}" = foto ]; then
  shift
  [[ "$*" =~ ^[0-9]+(\ [0-9]+)*$ ]] || { echo "foto: nur ganze Sekunden, zum Beispiel: foto 5 9"; exit 2; }
  # Frischer Speicherstand fuer jeden Testlauf
  if [ "${SPIELSTAND:-}" != behalten ]; then
    if [ -n "${SPIELSTAND:-}" ]; then
      STAND=work/run/$SPIELSTAND
      [ -d "$STAND" ] || { echo "Spielstand fehlt: $STAND"; exit 2; }
    else
      STAND=$(mktemp -d); trap 'rmdir "$STAND"' EXIT
    fi
    rsync -a --delete "$STAND/" "$HEIM/nand/"
  fi
  export EXE HEIM ZEITEN="$*" ZIEL=$PWD/work/run
  [ "$ORDNER" = work/test ] || ZIEL=$HEIM
  export ZIEL WIICOMPILED_NO_FATAL_POPUP=1
  # Stumm: SDL nimmt den Ton im gleichen Takt ab, gibt ihn aber nicht aus. Mit Ton: SDL_AUDIO_DRIVER= vorher selbst setzen
  export SDL_AUDIO_DRIVER="${SDL_AUDIO_DRIVER-dummy}"
  # Echte Gamepads ueberhoeren: der Nutzer spielt vielleicht nebenan. Nur das Test-Gamepad des Programms zaehlt
  export SDL_GAMECONTROLLER_IGNORE_DEVICES_EXCEPT="0x1209/0x0001"
  # Die Sekunden zaehlen ab Programmstart, deshalb hier nicht auf den Shader-Vorrat warten (mit =1 doch)
  export WIICOMPILED_SHADER_WAIT="${WIICOMPILED_SHADER_WAIT-0}"
  export ZEITRAFFER="" RAFFER=""
  if [ -n "${VORSPULEN:-}" ]; then
    [[ "$VORSPULEN ${TEMPO:=4}" =~ ^[0-9]+\ [1-9][0-9]*$ ]] && [ "$VORSPULEN" -ge 6 ] || { echo "VORSPULEN: ganze Sekunden ab 6, TEMPO: ganze Zahl"; exit 2; }
    RAFFER=$HEIM/zeitraffer.so ZEITRAFFER="6 $VORSPULEN $TEMPO"
    cc -O2 -Wall -Wextra -shared -fPIC -o "$RAFFER" tools/zeitraffer.c -ldl || exit 1
    HERTZ=(-r 480)  # sonst haelt der 60-Hz-Bildschirm das Spiel bei doppeltem Tempo fest
  fi
  rm -f "$ZIEL"/bild_*.png
  exec > "$HEIM/lauf.log" 2>&1
  timeout -k 5 $(( $(printf '%s\n' "$@" | sort -n | tail -1) + 20 )) \
    gamescope --backend headless -W 1280 -H 720 "${HERTZ[@]}" -- bash -c '
      # Spielsekunde -> echte Millisekunden seit Start
      echt() { local A=${1} B; set -- $ZEITRAFFER; B=${2:-0}
        [ $# = 3 ] && [ "$A" -gt "$1" ] || { echo $((A * 1000)); return; }
        [ "$A" -lt "$B" ] && echo $(($1 * 1000 + (A - $1) * 1000 / $3)) || echo $(($1 * 1000 + (B - $1) * 1000 / $3 + (A - B) * 1000)); }
      LD_PRELOAD="$RAFFER" "$EXE" & P=$!; T=0; echo $P > "$HEIM/pid"
      for S in $ZEITEN; do
        N=$(echt "$S"); W=$((N - T)); T=$N
        # Endet das Spiel vorher, nicht weiter warten
        sleep "$((W / 1000)).$(printf %03d $((W % 1000)))" & S1=$!
        wait -n $P $S1; kill -0 $P 2>/dev/null || { kill $S1; break; }
        gamescopectl screenshot "$ZIEL/bild_$S.png"
      done
      sleep 2; kill -9 $P 2>/dev/null; wait $P; echo "Spiel beendet, Code $? (137 = vom Skript beendet)"'
  exit
fi
[ -n "${1:-}" ] && set -- timeout -k 3 "$1" || set --
exec > >(tee work/run/letzter_lauf.log) 2>&1
"$@" "$EXE"; echo "Ende mit Code $?"
