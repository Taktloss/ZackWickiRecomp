#!/bin/bash
# Richtet Zack & Wiki auf einem Linux-Rechner ein: prueft die Programme, liest die eigene Disc, uebersetzt und baut das Spiel.
#
#   ./einrichten.sh                  fragt nach der Disc (Fenster oder Eingabe)
#   ./einrichten.sh DATEI            Disc als ISO, WBFS, RVZ, WIA, CISO, GCZ, NFS, NKit oder entpackter Ordner
#   ./einrichten.sh --menue          traegt das Spiel danach auch ins Startmenue des Rechners ein
#   ./einrichten.sh --kerne 8        so viele CPU-Kerne benutzen (sonst alle bis auf zwei)
#   ./einrichten.sh --pruefen        nur nachsehen, was fehlt
#   ./einrichten.sh --trotzdem DATEI auch eine Disc nehmen, deren Dateien von der bekannten abweichen
#
# Ein neuer Aufruf macht dort weiter, wo der letzte aufgehoert hat. Installiert nichts im System, alles bleibt in diesem Ordner
# (ref/ und work/). Das Ergebnis enthaelt uebersetzten Spielcode und ist nur fuer den eigenen Gebrauch.
set -euo pipefail
VON=$PWD; cd "$(dirname "$(readlink -f "$0")")"
DISC='' TROTZDEM='' MENUE='' NUR_PRUEFEN='' KERNE=$(($(nproc) > 3 ? $(nproc) - 2 : 1))
while [ $# -gt 0 ]; do
  case $1 in
    --menue) MENUE=1 ;;
    --trotzdem) TROTZDEM=1 ;;
    --pruefen) NUR_PRUEFEN=1 ;;
    --kerne) KERNE=${2:-}; shift; [[ "$KERNE" =~ ^[1-9][0-9]*$ ]] || { echo "--kerne: Zahl ab 1"; exit 2; } ;;
    -h|--help) sed -n '2,12p' "$0" | cut -c3-; exit ;;
    -*) echo "Unbekannt: $1 (Hilfe: --help)"; exit 2 ;;
    /*|\~*) DISC=$1 ;;
    *) DISC=$VON/$1 ;;
  esac
  shift
done
[ "$KERNE" -gt "$(nproc)" ] && KERNE=$(nproc)
mkdir -p work ref
LOG=$PWD/work/einrichtung.log; : > "$LOG"
ende() { echo; echo "FEHLER: $1"; exit 1; }

# --- Was da sein muss ---
case " $(. /etc/os-release 2>/dev/null; echo "${ID:-} ${ID_LIKE:-}") " in
  *' arch '*) ART=arch HOLEN='sudo pacman -S --needed' ;;
  *' debian '*|*' ubuntu '*) ART=debian HOLEN='sudo apt install' ;;
  *) ART=fedora HOLEN='sudo dnf install' ;;
esac
FEHLT=()
braucht() { # Pruefbefehl, Paket bei Fedora, Debian, Arch
  eval "$1" >/dev/null 2>&1 && return
  case $ART in arch) FEHLT+=($4) ;; debian) FEHLT+=($3) ;; *) FEHLT+=($2) ;; esac
}
braucht 'command -v git' git git git
braucht 'command -v clang++' clang clang clang
braucht 'command -v cmake' cmake cmake cmake
braucht 'command -v ninja' ninja-build ninja-build ninja
braucht 'command -v cargo || test -x "$HOME/.cargo/bin/cargo"' cargo cargo rust
braucht 'python3 -c "import sys; assert sys.version_info >= (3, 11)"' python3 python3 python
braucht 'dotnet --list-sdks | grep -E "^([89]|[1-9][0-9])\." && dotnet --list-runtimes | grep "NETCore.App 8\."' dotnet-sdk-8.0 dotnet-sdk-8.0 dotnet-sdk-8.0
braucht 'command -v pkg-config' pkgconf-pkg-config pkg-config pkgconf
# Diese Pakete braucht SDL fuer Fenster (X11 und Wayland), Gamepads und Ton. Ohne sie baut es, hat aber zum Beispiel keinen Ton.
for PAAR in x11:libX11-devel:libx11-dev:libx11 xext:libXext-devel:libxext-dev:libxext xrandr:libXrandr-devel:libxrandr-dev:libxrandr \
  xcursor:libXcursor-devel:libxcursor-dev:libxcursor xi:libXi-devel:libxi-dev:libxi xfixes:libXfixes-devel:libxfixes-dev:libxfixes \
  xscrnsaver:libXScrnSaver-devel:libxss-dev:libxss xtst:libXtst-devel:libxtst-dev:libxtst \
  xkbcommon:libxkbcommon-devel:libxkbcommon-dev:libxkbcommon wayland-client:wayland-devel:libwayland-dev:wayland \
  egl:libglvnd-devel:libegl-dev:libglvnd libudev:systemd-devel:libudev-dev:systemd-libs dbus-1:dbus-devel:libdbus-1-dev:dbus; do
  IFS=: read -r TEIL F D A <<< "$PAAR"
  braucht "pkg-config --exists $TEIL" "$F" "$D" "$A"
done
braucht 'pkg-config --exists libpipewire-0.3 || pkg-config --exists libpulse' pipewire-devel libpipewire-0.3-dev libpipewire
if [ ${#FEHLT[@]} -gt 0 ]; then
  echo "Es fehlen noch Programme. Bitte installieren und danach ./einrichten.sh erneut starten:"
  echo; echo "  $HOLEN ${FEHLT[*]}"; echo
  [ "$ART" = arch ] && echo "Auf dem Steam Deck vorher das System beschreibbar machen oder in Distrobox arbeiten."
  exit 1
fi
export PATH=$PATH:$HOME/.cargo/bin
PLATZ=$(df -Pk . | awk 'NR==2{print int($4 / 1048576)}')
[ -x work/build-game/WiiCompiled ] || [ "$PLATZ" -ge 8 ] || ende "Zu wenig Platz: $PLATZ GB frei, nötig sind 8 GB."
echo "Alle Programme sind da, $PLATZ GB frei, $KERNE Kerne."
[ -z "$NUR_PRUEFEN" ] || exit 0

# --- Schritte: Ausgabe ins Protokoll, bei einem Fehler das Ende davon zeigen ---
NR=0
schritt() { # Name, Befehl …
  NR=$((NR + 1)); local AB=$SECONDS; printf '[%d/7] %s … ' "$NR" "$1"; echo "=== $1" >> "$LOG"; shift
  if ! nice -n 10 bash -euo pipefail -c "$1" >> "$LOG" 2>&1; then
    # Nur dieser Schritt, und wenn er selbst sagt, was los ist, nur das
    echo "FEHLER"; echo; local TEXT; TEXT=$(awk '/^=== /{t="";next} {t=t $0 "\n"} END{printf "%s",t}' "$LOG")
    grep -A3 '^Fehler: ' <<< "$TEXT" | cut -c1-600 || tail -n 15 <<< "$TEXT" | cut -c1-300
    ende "Das ganze Protokoll steht in $LOG"
  fi
  echo "fertig ($((SECONDS - AB)) s)"
}

# --- Disc ---
# Eine genannte Disc wird immer gelesen, ausser es ist noch dieselbe wie beim letzten Mal.
kennung() { stat -Lc '%n %s %Y' "$1"; }
if [ -n "$DISC" ] || [ ! -f work/disc/sys/main.dol ]; then
  if [ -z "$DISC" ]; then
    TITEL='Zack & Wiki: eigene Disc auswählen (Europa, RTZP08)'
    if [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ] && command -v kdialog >/dev/null; then
      DISC=$(kdialog --title "$TITEL" --getopenfilename "$HOME" 2>/dev/null) || true
    elif [ -n "${DISPLAY:-}${WAYLAND_DISPLAY:-}" ] && command -v zenity >/dev/null; then
      DISC=$(zenity --file-selection --title="$TITEL" 2>/dev/null) || true
    elif [ -t 0 ]; then
      read -rep 'Pfad der eigenen Disc: ' DISC
    fi
  fi
  [ -n "$DISC" ] || ende "Keine Disc ausgewählt. Aufruf: ./einrichten.sh DATEI"
  DISC=${DISC/#\~/$HOME}
  [[ "$DISC" = /* ]] || DISC=$VON/$DISC
  [ -e "$DISC" ] || ende "Nicht gefunden: $DISC"
  DISC=$(readlink -f "$DISC")
  [ "$DISC" != "$PWD/work/disc" ] || DISC=''
fi
if [ -f "$DISC" ] && [ -f work/disc/sys/main.dol ] && [ "$(cat work/disc.quelle 2>/dev/null)" = "$(kennung "$DISC")" ]; then DISC=''; fi
export DISC TROTZDEM KENNUNG="${DISC:+$(kennung "$DISC")}" KERNE CARGO_BUILD_JOBS=$KERNE

# hole ORDNER QUELLE COMMIT: genau diesen Stand, nichts anderes
export HOLE='hole() {
  if [ "$(git -C "$1" rev-parse HEAD 2>/dev/null)" = "$3" ]; then return; fi
  [ ! -e "$1" ] || { echo "$1 hat einen anderen Stand als $3. Bitte den Ordner wegräumen."; exit 1; }
  rm -rf "$1.neu"; git clone --no-checkout "$2" "$1.neu"; git -C "$1.neu" checkout --detach "$3"
  git -C "$1.neu" submodule update --init --recursive; mv "$1.neu" "$1"
}'
schritt 'Quellen holen' 'eval "$HOLE"
  hole ref/aurora-wiicompiled https://github.com/patchzyy/aurora-wiicompiled.git 224f70b24f6b46e5019c80baba06a0eb95fa7c19
  hole ref/nod https://github.com/encounter/nod.git ebd80cac99b48a323200d84365e07a58cc27412d
  [ -x work/dtk/dtk ] || hole ref/decomp-toolkit https://github.com/encounter/decomp-toolkit.git 3eb731496df4166bd26a0fe7979645f9262757ba'
schritt 'Werkzeuge bauen' '
  [ -x ref/nod/target/release/nodtool ] || (cd ref/nod && cargo build --release --locked -p nodtool)
  mkdir -p work/dtk
  [ -x work/dtk/dtk ] || { (cd ref/decomp-toolkit && cargo build --release --locked --bin dtk) && cp ref/decomp-toolkit/target/release/dtk work/dtk/dtk; }
  # Ohne die Abfrage von Sicherheitsmeldungen: ist der Dienst nicht erreichbar, scheitert sonst der Bau
  dotnet build engine/wiicompiled/translator/src/Translator.Cli/Translator.Cli.csproj -c Release -p:NuGetAudit=false'
schritt 'Disc lesen und prüfen' '
  [ -n "$DISC" ] || { echo "Schon gelesen: work/disc"; exit 0; }
  rm -rf work/disc.neu work/disc.neu.*   # auch Reste eines abgebrochenen Laufs
  MELDUNG=$(python3 tools/disc.py "$DISC" work/disc.neu 2>&1) || { echo "$MELDUNG"; exit 1; }
  echo "$MELDUNG"
  if grep -q "^WARNUNG" <<< "$MELDUNG" && [ -z "$TROTZDEM" ]; then
    rm -rf work/disc.neu
    echo "Fehler: Die Disc ist vermutlich beschädigt und wurde nicht übernommen. $(grep "^WARNUNG" <<< "$MELDUNG" | cut -d" " -f2-)"
    echo "Eine andere Kopie nehmen, oder mit --trotzdem doch diese benutzen."
    exit 1
  fi
  rm -rf work/disc; mv work/disc.neu work/disc; echo "$KENNUNG" > work/disc.quelle'
schritt 'Funktionen suchen' '
  if [ ! -s work/rtzp08/MAP.txt ]; then
    touch work/dtk/symbols.txt work/dtk/splits.txt; mkdir -p work/rtzp08
    work/dtk/dtk dol split projects/rtzp08/dtk.yml work/dtk/out
    python3 tools/make_function_map.py work/dtk/symbols.txt work/disc/sys/main.dol projects/rtzp08/keine_funktionen.txt work/rtzp08/MAP.neu
    mv work/rtzp08/MAP.neu work/rtzp08/MAP.txt
  fi'
schritt 'Spiel übersetzen und bauen, das dauert am längsten' 'tools/build_game.sh "$KERNE"'
schritt 'Ergebnis prüfen' '
  test -x work/build-game/WiiCompiled
  ! ldd work/build-game/WiiCompiled | grep "not found"'
if [ -n "$MENUE" ]; then
  ZIEL=${XDG_DATA_HOME:-$HOME/.local/share}/applications/zackwiki-recomp.desktop
  mkdir -p "$(dirname "$ZIEL")"
  printf '[Desktop Entry]\nType=Application\nName=Zack & Wiki\nExec="%s/tools/run_game.sh"\nPath=%s\nIcon=applications-games\nCategories=Game;\n' "$PWD" "$PWD" > "$ZIEL"
  schritt 'Eintrag im Startmenü' "test -f '$ZIEL'"
else
  schritt 'Eintrag im Startmenü (nur mit --menue)' true
fi
echo; echo "Fertig. Das Spiel starten mit: tools/run_game.sh"
