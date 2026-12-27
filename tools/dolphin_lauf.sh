#!/bin/bash
# Startet das Spiel aus der eigenen Disc in Dolphin, ohne sichtbares Fenster, zum Vergleich mit tools/run_game.sh foto.
# dolphin_lauf.sh ORDNER SEKUNDEN   ORDNER = work/test…; SPIELSTAND=Ordner in work/run wie bei run_game.sh; STUFE=0102 laedt diese Stufe; danach mit tools/live.py steuerbar
# Klicks mindestens 0,35 s halten (+ML 0.35 -ML). Tastennamen in WiimoteNew.ini gross schreiben, klein gilt als nicht belegt.
# Zeigen und Klicken mit echten Mausereignissen (M=, ML, MR), Tasten: 1 2 Return(+) BackSpace(-) e(schuetteln) r(aufrecht) f(stossen)
set -eu
cd "$(dirname "$0")/.."
[[ "$1" =~ ^work/test[A-Za-z0-9_]*$ ]] || { echo "ORDNER: nur work/test…"; exit 2; }
export FENSTER=RTZP08  # Fenstername fuer tools/live.py
HEIM=$PWD/$1; U=$HEIM/dolphin; W=$U/Wii/title/00010000/52545a50/data; mkdir -p "$U/Config" "$U/GameSettings" "$W"
# Unser Spielstand liegt unter 00010004, Dolphin sucht ihn beim Start von main.dol unter 00010000
[ -z "${SPIELSTAND:-}" ] || cp "work/run/$SPIELSTAND/title/00010004/52545a50/data/"* "$W/"
# STUFE=0102 (hex Gebiet, Nummer): die erste laufende Stufe springt dorthin, tools/dolphin_sprung.s
: > "$U/GameSettings/RTZP08.ini"
if [ -n "${STUFE:-}" ]; then
  clang --target=powerpc-none-eabi -c -Wa,-defsym,AREA=$((16#${STUFE:0:2})) -Wa,-defsym,NUM=$((16#${STUFE:2:2})) tools/dolphin_sprung.s -o "$HEIM/sprung.o"
  llvm-objcopy -O binary -j .text "$HEIM/sprung.o" "$HEIM/sprung.bin"
  python3 - "$HEIM/sprung.bin" > "$U/GameSettings/RTZP08.ini" <<'T'
import struct, sys
code = open(sys.argv[1], "rb").read() + bytes.fromhex("9421fef0")  # ersetzter Befehl
if len(code) % 8 == 0: code += bytes.fromhex("60000000")
code += bytes(4)
print("[Gecko]\n$Stufe\nC21BB578 %08X" % (len(code) // 8))
for a, b in struct.iter_unpack(">II", code): print("%08X %08X" % (a, b))
print("[Gecko_Enabled]\n$Stufe")
T
fi
cat > "$U/Config/Dolphin.ini" <<T
[Core]
GFXBackend = Vulkan
CPUThread = True
EnableCheats = True
WiimoteContinuousScanning = False
[DSP]
Backend = No Audio Output
[Display]
RenderToMain = False
RenderWindowWidth = 854
RenderWindowHeight = 480
Fullscreen = False
[Interface]
UsePanicHandlers = False
ConfirmStop = False
OnScreenDisplayMessages = False
[Analytics]
Enabled = False
PermissionAsked = True
[AutoUpdate]
UpdateTrack =
[Input]
BackgroundInput = True
T
cat > "$U/Config/GFX.ini" <<T
[Settings]
InternalResolution = 1
AspectRatio = 1
T
cat > "$U/Config/WiimoteNew.ini" <<T
[Wiimote1]
Source = 1
Device = XInput2/0/Virtual core pointer
Buttons/A = \`Click 1\`
Buttons/B = \`Click 3\`
Buttons/1 = \`1\`
Buttons/2 = \`2\`
Buttons/+ = Return
Buttons/- = BackSpace
IR/Up = \`Cursor Y-\`
IR/Down = \`Cursor Y+\`
IR/Left = \`Cursor X-\`
IR/Right = \`Cursor X+\`
IR/Auto-Hide = False
Shake/X = \`R\`
Shake/Y = \`F\`
Shake/Z = \`E\`
Extension = None
T
trap 'rm -f "$HEIM/umgebung"' EXIT
exec > "$HEIM/lauf.log" 2>&1
timeout -k 5 "$2" gamescope --backend headless -W 1280 -H 720 -- bash -c '
  echo $$ > "'"$HEIM"'/pid"; env -0 > "'"$HEIM"'/umgebung"
  # In einem frischen Ordner beachtet Dolphin RenderWindowWidth nicht
  (for i in $(seq 60); do sleep 1; W=$(xdotool search --onlyvisible --name "$FENSTER" | head -1); [ -z "$W" ] || { sleep 1; xdotool windowsize "$W" 854 480; break; }; done) &
  exec flatpak run --die-with-parent --filesystem="'"$PWD"'" --unshare=network --nosocket=wayland --socket=x11 \
    org.DolphinEmu.dolphin-emu -u "'"$U"'" -b -e "'"$PWD"'/work/disc_dolphin/DATA/sys/main.dol"'
