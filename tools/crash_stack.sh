#!/bin/bash
# Startet das Spiel ohne Fenster unter gdb und schreibt die Aufrufkette bei jeder Speicherverletzung und beim Absturz.
# crash_stack.sh [SEK]: hoechstens SEK Sekunden (sonst 40). Alles in work/run/absturz.txt, gezeigt werden die letzten Ketten.
cd "$(dirname "$0")/.."
export XDG_DATA_HOME=$PWD/work/test WIICOMPILED_NO_FATAL_POPUP=1 SDL_AUDIO_DRIVER=dummy
[ -f work/test/WiiCompiled/Config.toml ] || { echo "Zuerst einmal tools/run_game.sh foto 5"; exit 1; }
mkdir -p work/run
cat > work/run/absturz.gdb <<G
set pagination off
set debuginfod enabled off
set breakpoint pending on
handle SIGUSR1 SIGUSR2 SIGPIPE nostop noprint pass
break Memory::AccessViolation::AccessViolation
commands
silent
echo \n=== Speicherverletzung\n
bt 16
continue
end
run
echo \n=== Ende\n
bt 20
G
taskset -c 0-3 timeout -k 5 "${1:-40}" gamescope --backend headless -W 1280 -H 720 -- \
  gdb -batch -x work/run/absturz.gdb work/build-game/WiiCompiled > work/run/absturz.txt 2>&1 </dev/null
awk '/^=== /{print; next} /^#/{print substr($0,1,170)}' work/run/absturz.txt | tail -${ZEILEN:-40}
