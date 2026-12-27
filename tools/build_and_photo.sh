#!/bin/bash
# Baut (build_game.sh, 4 Kerne), startet ohne Fenster und zeigt das Wichtige aus dem Protokoll.
# build_and_photo.sh SEK [SEK ...]: Bilder nach so vielen Sekunden in work/run/bild_SEK.png
cd "$(dirname "$0")/.."
tools/build_game.sh > work/build-game.log 2>&1; C=$?
grep -E 'error:|undefined|CMake Error|failed:' work/build-game.log | cut -c1-250 | head -20
echo "Bau: Code $C"; [ $C = 0 ] || exit $C
tools/run_game.sh foto "$@"
grep -vE '^ +(Op|%)|^ *%|has no known|hexdump|\]   0x|xkbcomp|amescope|^>|XKEYB|\(lsfg|^\[runtime\] (GPR|SRR|PC=)' work/test/lauf.log |
  sed -n '/WPAD/,$p' | cut -c1-240 | head -${ZEILEN:-80}
md5sum work/run/bild_*.png 2>/dev/null; true
