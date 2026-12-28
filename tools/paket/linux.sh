#!/bin/bash
# Baut das AppImage fuer Linux und Steam Deck nach work/paket. Es enthaelt keinen Spielcode: das Spiel entsteht beim ersten Start
# aus der Disc des Spielers (tools/paket/einrichtung). Laedt nichts herunter. Vorher tools/build_game.sh.
# Braucht:
#   BAUCONTAINER  Podman-Abbild mit Ubuntu 22.04, CMake ab 3.25, Ninja und den Entwicklerpaketen fuer SDL3 (X11, Wayland, PipeWire, …)
#   LLVM          llvm-mingw fuer Linux (github.com/mstorsjo/llvm-mingw, llvm-mingw-20261006-ucrt-ubuntu-22.04-x86_64), baut auch fuer Linux
#   work/paket/gcc13   aus dem Ubuntu-PPA ubuntu-toolchain-r: /usr/include/c++/13, /usr/include/x86_64-linux-gnu/c++/13, /usr/lib/gcc/x86_64-linux-gnu/13
#   LAUFZEIT      runtime-x86_64 von github.com/AppImage/type2-runtime
# linux.sh [Kerne], ohne Angabe 4. Dauer beim ersten Mal etwa 5 min.
set -euo pipefail
cd "$(dirname "$0")/../.."
KERNE=${1:-4} ROOT=$PWD P=$PWD/work/paket
BAUCONTAINER=${BAUCONTAINER:-localhost/rentahero-appimage-build:22.04}
LLVM=${LLVM:-$HOME/.local/opt/llvm-mingw-20261006-ucrt-ubuntu-22.04-x86_64}
LAUFZEIT=${LAUFZEIT:-$P/runtime-x86_64}
G=$P/gcc13 L=usr/lib/gcc/x86_64-linux-gnu/13
for f in "$LLVM/bin/clang++" "$G/$L/libstdc++.a" "$LAUFZEIT" work/rtzp08/MAP.txt work/rtzp08/generated/build_shards/shards.cmake ref/nod/Cargo.toml; do
  [ -e "$f" ] || { echo "Es fehlt: $f (siehe Dateikopf)"; exit 1; }
done
echo "2fca8b443c92510f1483a883f60061ad09b46b978b2631c807cd873a47ec260d  $LAUFZEIT" | sha256sum -c --quiet
taskset -cp "0-$((KERNE - 1))" $$ >/dev/null; renice -n 10 $$ >/dev/null 2>&1 || true
container() {
  podman run --rm --network none --security-opt label=disable -v "$ROOT:$ROOT" -v "$LLVM:/llvm:ro" -v "$G/usr/include/c++/13:/usr/include/c++/13:ro" \
    -v "$G/usr/include/x86_64-linux-gnu/c++/13:/usr/include/x86_64-linux-gnu/c++/13:ro" -v "$G/$L:/$L:ro" -w "$ROOT" "$BAUCONTAINER" taskset -c "0-$((KERNE - 1))" "$@"
}
tools/patch_aurora.sh
mkdir -p "$P/deps"
for d in work/deps/*-src; do [ -d "$P/deps/$(basename "$d")" ] || cp -r --reflink=auto "$d" "$P/deps/"; done

echo "== Laufzeit und Startfenster"
container bash tools/paket/im_container.sh "$KERNE" > "$P/bau.log" 2>&1 || { grep -E " error|FAILED|Error" "$P/bau.log" | head; echo "Protokoll: $P/bau.log"; exit 1; }
echo "== nodtool ohne Pfade dieses Rechners"
RUSTFLAGS="--remap-path-prefix=$HOME/.cargo=cargo --remap-path-prefix=$ROOT=zackwiki" CFLAGS="-ffile-prefix-map=$HOME/.cargo=cargo -ffile-prefix-map=$ROOT=zackwiki" \
  cargo build --release --locked --offline -p nodtool --manifest-path ref/nod/Cargo.toml --target-dir "$P/nod" -j "$KERNE" > "$P/nod.log" 2>&1 || { tail "$P/nod.log"; exit 1; }
echo "== Einrichtung und Übersetzer"
tools/paket/werkzeug.sh linux-x64
echo "== Paket zusammenstellen"
container python3 tools/paket/zusammenstellen.py linux work/paket/build work/paket/werkzeug-linux-x64 work/paket/nod/release/nodtool work/paket/linux
rm -rf "$P/systemlizenzen"
container bash -c 'mkdir -p work/paket/systemlizenzen; cp /usr/share/doc/libc6-dev/copyright work/paket/systemlizenzen/glibc.txt; cp /usr/share/doc/libstdc++-12-dev/copyright work/paket/systemlizenzen/libstdcpp-libgcc.txt; cp /usr/share/doc/linux-libc-dev/copyright work/paket/systemlizenzen/linux-kopfdateien.txt
  for name in GPL-2 GPL-3 LGPL-2 LGPL-2.1 LGPL-3; do cp -L /usr/share/common-licenses/$name work/paket/systemlizenzen/$name.txt; done'
python3 tools/paket/lizenzen.py linux work/paket/linux work/paket/systemlizenzen
cp tools/paket/anleitung/*.txt work/paket/linux/
mkdir -p "$P/Anleitung"; cp tools/paket/anleitung/*.txt "$P/Anleitung/"
tools/paket/quellen.sh
echo "== Prüfen, dass nichts aus dem Spiel darin ist"
python3 tools/paket/pruefen.py work/paket/linux work/disc work/rtzp08/generated

echo "== AppImage"
cat > work/paket/linux/AppRun <<'T'
#!/bin/sh
exec "$(dirname "$(readlink -f "$0")")/start" "$@"
T
chmod +x work/paket/linux/AppRun
cat > work/paket/linux/zackwiki.desktop <<'T'
[Desktop Entry]
Type=Application
Name=Zack & Wiki
Comment=Zack & Wiki für den PC, mit der eigenen Disc
Exec=start
Icon=zackwiki
Categories=Game;
Terminal=false
T
cp engine/wiicompiled/runtime/resources/WiiCompiled.png work/paket/linux/zackwiki.png
ln -sf zackwiki.png work/paket/linux/.DirIcon
OUT=$P/ZackWiki-x86_64.AppImage; rm -f "$P/linux.squashfs"
mksquashfs work/paket/linux "$P/linux.squashfs" -root-owned -noappend -comp zstd -Xcompression-level 19 -b 512K -processors "$KERNE" -quiet -no-progress
cat "$LAUFZEIT" "$P/linux.squashfs" > "$OUT.neu"; rm "$P/linux.squashfs"; chmod +x "$OUT.neu"; mv "$OUT.neu" "$OUT"
ls -la "$OUT"; sha256sum "$OUT"
