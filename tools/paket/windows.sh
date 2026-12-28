#!/bin/bash
# Baut das ZIP fuer Windows unter Linux nach work/paket. Wie linux.sh: kein Spielcode darin, das Spiel entsteht beim ersten Start.
# Laedt nichts herunter. Vorher tools/build_game.sh. Braucht ausgepackt, geprueft mit SHA-256:
#   LLVM                      llvm-mingw-20261006-ucrt-ubuntu-22.04-x86_64.tar.xz (github.com/mstorsjo/llvm-mingw), baut hier
#   work/win/llvm-host/…      llvm-mingw-20261006-ucrt-x86_64.zip, dieselbe Fassung fuer Windows, kommt verkleinert ins Paket
#                             317492c456aa27ee607a5919f1d2d38dcdc1112516a24d0bf4b00d078f52d17a
#   work/win/laden/nodtool.exe  nodtool-windows-x86_64.exe v2.0.0-alpha.12 (github.com/encounter/nod)
#                             f65de62c44f0ad5d179eff85bd1e92099713ffacbf717f651fb761129a25c7bc
#   work/win/dawn             siehe tools/build_windows.sh
# windows.sh [Kerne], ohne Angabe 4
set -euo pipefail
cd "$(dirname "$0")/../.."
KERNE=${1:-4} P=$PWD/work/paket
LLVM=${LLVM:-$HOME/.local/opt/llvm-mingw-20261006-ucrt-ubuntu-22.04-x86_64}
HOST=work/win/llvm-host/llvm-mingw-20261006-ucrt-x86_64
for f in "$LLVM/bin/x86_64-w64-mingw32-clang++" $HOST/bin/clang-23.exe work/win/laden/nodtool.exe work/win/dawn/lib work/rtzp08/MAP.txt work/rtzp08/generated/build_shards/shards.cmake; do
  [ -e "$f" ] || { echo "Es fehlt: $f (siehe Dateikopf)"; exit 1; }
done
echo "f65de62c44f0ad5d179eff85bd1e92099713ffacbf717f651fb761129a25c7bc  work/win/laden/nodtool.exe" | sha256sum -c --quiet
taskset -cp "0-$((KERNE - 1))" $$ >/dev/null; renice -n 10 $$ >/dev/null 2>&1 || true
tools/patch_aurora.sh
mkdir -p "$P/deps"
for d in work/deps/*-src; do [ -d "$P/deps/$(basename "$d")" ] || cp -r --reflink=auto "$d" "$P/deps/"; done
echo "== Laufzeit und Startfenster"
tools/paket/windows_bau.sh "$LLVM" "$KERNE" > "$P/bau-win.log" 2>&1 || { grep -E " error|FAILED|Error" "$P/bau-win.log" | head; echo "Protokoll: $P/bau-win.log"; exit 1; }
echo "== Einrichtung und Übersetzer"
tools/paket/werkzeug.sh win-x64
echo "== Paket zusammenstellen"
python3 tools/paket/zusammenstellen.py windows work/paket/build-win work/paket/werkzeug-win-x64 work/win/laden/nodtool.exe work/paket/ZackWiki "$LLVM" $HOST
python3 tools/paket/lizenzen.py windows work/paket/ZackWiki "$LLVM/x86_64-w64-mingw32/share/mingw32"
tools/paket/quellen.sh
cp tools/paket/anleitung/*.txt work/paket/ZackWiki/; sed -i 's/$/\r/; 1s/^/\xEF\xBB\xBF/' work/paket/ZackWiki/*.txt  # Editor in Windows: Zeilenenden, UTF-8
echo "== Prüfen, dass nichts aus dem Spiel darin ist"
python3 tools/paket/pruefen.py work/paket/ZackWiki work/disc work/rtzp08/generated
echo "== ZIP"
OUT=$P/ZackWiki-Windows.zip; rm -f "$OUT"
(cd "$P" && zip -q -9 -r -X "$OUT" ZackWiki)
ls -la "$OUT"; sha256sum "$OUT"
