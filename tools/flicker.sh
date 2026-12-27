#!/bin/bash
# Sucht Flackern: startet das Spiel ohne Fenster und macht von Sekunde VON bis BIS so viele Bilder wie moeglich.
# flicker.sh VON BIS   (Tasten wie immer ueber WIICOMPILED_INPUT_SCRIPT). Bilder in work/test_flackern/dicht.
# Gemeldet werden Einzelbilder, deren Helligkeit stark von beiden Nachbarn abweicht (so sieht ein falscher Bildpuffer aus).
cd "$(dirname "$0")/.."
VON=${1:?VON BIS}; BIS=${2:?VON BIS}
H=$PWD/work/test_flackern; mkdir -p "$H"; rm -rf "$H/dicht"; mkdir -p "$H/dicht"
[ -f "$H/WiiCompiled/Config.toml" ] || { mkdir -p "$H/WiiCompiled" "$H/nand"; sed "s|/work/test/|/work/test_flackern/|" work/test/WiiCompiled/Config.toml > "$H/WiiCompiled/Config.toml"; }
export XDG_DATA_HOME=$H H VON BIS WIICOMPILED_NO_FATAL_POPUP=1 SDL_AUDIO_DRIVER=dummy
taskset -c 0-3 timeout -k 5 $((BIS + 20)) gamescope --backend headless -W 1280 -H 720 -- bash -c '
  work/build-game/WiiCompiled & P=$!; sleep "$VON"; N=0
  while [ $SECONDS -lt "$BIS" ] && kill -0 $P 2>/dev/null; do
    B=$(printf "%s/dicht/%05d.png" "$H" $N); gamescopectl screenshot "$B"
    for _ in $(seq 40); do [ -s "$B" ] && break; sleep 0.01; done; N=$((N + 1))
  done
  sleep 1; kill -9 $P' > "$H/lauf.log" 2>&1
python3 - "$H/dicht" <<'P'
import subprocess, sys, glob
files = sorted(glob.glob(sys.argv[1] + "/*.png"))
out = subprocess.run(["magick", "identify", "-format", "%[fx:mean] ", *files], capture_output=True, text=True).stdout.split()
mean = [float(x) for x in out]
bad = [(files[i][-9:], round(mean[i], 3)) for i in range(1, len(mean) - 1)
       if min(abs(mean[i] - mean[i - 1]), abs(mean[i] - mean[i + 1])) > 0.03 and (mean[i] - mean[i - 1]) * (mean[i] - mean[i + 1]) > 0]
print(f"{len(mean)} Bilder, Helligkeit {min(mean):.3f} bis {max(mean):.3f}, Ausreisser: {len(bad)}", *bad[:20])
P
