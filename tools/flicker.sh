#!/bin/bash
# Sucht Flackern: startet das Spiel ohne Fenster, nimmt jedes gezeigte Bild auf und wertet die Bilder in Kacheln aus.
# flicker.sh SEK [warm]   (Tasten ueber WIICOMPILED_INPUT_SCRIPT, Ordner ueber TESTORDNER, sonst work/test_flackern)
# Ohne "warm" beginnt jeder Lauf mit leerem Shader-Speicher wie beim allerersten Start, auch dem des Grafiktreibers.
# EINSTELLUNG="skip_unready_pipelines = true": Zeile fuer den Abschnitt [video], nur fuer diesen Lauf
# Das Video bleibt in TESTORDNER/film.mkv, auffaellige Bilder liegen in TESTORDNER/treffer
cd "$(dirname "$0")/.."
SEK=${1:?Sekunden}; [[ "$SEK" =~ ^[0-9]+$ ]] || { echo "flicker.sh SEK [warm]"; exit 2; }
export TESTORDNER=${TESTORDNER:-work/test_flackern}
[[ "$TESTORDNER" =~ ^work/test[A-Za-z0-9_]*$ ]] || { echo "TESTORDNER: nur work/test…"; exit 2; }
D=$TESTORDNER; mkdir -p "$D"; rm -f "$D/pid" "$D/film.mkv"
if [ "${2:-}" != warm ]; then rm -rf "$D/WiiCompiled"; export MESA_SHADER_CACHE_DISABLE=true; fi
if [ -n "${EINSTELLUNG:-}" ]; then
  mkdir -p "$D/WiiCompiled"
  printf '[video]\nwidescreen = true\nforce_aspect = true\nvsync = true\n%s\n\n[network]\nenabled = false\n\n[paths]\ndvd_root = "%s"\nnand_root = "%s"\n' \
    "$EINSTELLUNG" "$PWD/work/disc" "$PWD/$D/nand" > "$D/WiiCompiled/Config.toml"
fi
taskset -c 0-3 nice -n 15 tools/run_game.sh foto "$SEK" </dev/null >/dev/null 2>&1 &
LAUF=$!
for _ in $(seq 100); do [ -s "$D/pid" ] && break; sleep 0.05; done
G=$(cat "$D/pid") || { echo "Spiel startet nicht, siehe $D/lauf.log"; exit 1; }
# Der Bildstrom gehoert zu dem gamescope, das unser Spiel gestartet hat
while [ -n "$G" ] && [ "$G" != 1 ] && [[ ! "$(cat "/proc/$G/comm")" =~ ^gamescope(-wl)?$ ]]; do G=$(ps -o ppid= -p "$G" | tr -d " "); done
for _ in $(seq 60); do
  N=$(pw-dump | python3 -c '
import json, sys
D = json.load(sys.stdin)
def props(o): return (o.get("info") or {}).get("props") or {}
C = {o["id"]: props(o).get("application.process.id", props(o).get("pipewire.sec.pid")) for o in D if o["type"].endswith("Client")}
for o in D:
    p = props(o)
    if o["type"].endswith("Node") and p.get("node.name") == "gamescope" and C.get(p.get("client.id")) == int(sys.argv[1]): print(p["object.serial"])
' "$G"); [ -n "$N" ] && break; sleep 0.05
done
[ -n "$N" ] || { echo "Kein Bildstrom von gamescope gefunden"; wait $LAUF; exit 1; }
taskset -c 0-3 nice -n 10 timeout -s INT $((SEK - 1)) gst-launch-1.0 -q -e pipewiresrc target-object="$N" do-timestamp=true \
  ! queue max-size-buffers=0 max-size-bytes=0 max-size-time=3000000000 ! videoconvert ! video/x-raw,format=I420 ! y4menc ! fdsink fd=1 2>"$D/film.err" |
  taskset -c 0-3 ffmpeg -loglevel error -y -f yuv4mpegpipe -i - -c:v ffv1 -g 1 -threads 2 "$D/film.mkv"
wait $LAUF
taskset -c 0-3 nice -n 15 python3 tools/flicker_eval.py "$D/film.mkv" "$D/treffer"
