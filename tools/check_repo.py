#!/usr/bin/env python3
"""Verhindert, dass Spieldaten ins Repo gelangen. Prueft alles, was git verfolgt oder vorgemerkt hat.

check_repo.py            prueft den Index (Exitcode 1 bei Fund)
check_repo.py --install  richtet das Skript als pre-commit-Hook ein
"""
import hashlib, re, subprocess, sys
from pathlib import Path

BAD_NAME = re.compile(r"\.(wbfs|wbf\d|iso|gcm|nfs|rvz|wia|gcz|ciso|dol|rso|rel|sel|thp|rsd|rsp|cpk|brsar|arc|brres|ssd|mds|whd|bnr|tpl|wad|nkit.*)$"
                      r"|(^|/)(ref|work|generated)/|(^|/)func_8[0-9a-f]{7}\.cpp$|(^|/)(keys\.bin|common-key[^/]*)$", re.I)
# Kopfdaten: DOL, REL/RSO sind kopflos und laufen ueber Name und Groesse. Rest ueber Magie.
MAGIC = [(0, b"WBFS"), (0, b"RVZ\x01"), (0, b"WIA\x01"), (0, b"CISO"), (0, b"THP\0"), (0, b"CPK "), (0, b"RSAR"), (0, b"bres"), (0, b"EGGS"), (0, b"\x01\xc0\x0b\xb1"), (0, b"Yaz0"),
         (0, b"U\xaa8-"), (0, b"\0\x20\xaf\x30"), (0x18, b"\x5d\x1c\x9e\xa3"), (0, b"DAT\0")]
BIG = 2_000_000
HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE / "paket"))
import schluessel
KEYS_KNOWN = schluessel.QUELLE.exists()    # die Schluessel stehen nur in ref/nod, ohne den Ordner entfaellt diese Pruefung
def checksums(path): return {tuple(line.split("  ", 1)) for line in path.read_text(encoding="utf-8").splitlines()}
BINARY_OK = checksums(HERE / "erlaubte_binaerdateien.sha1")              # von Upstream: genau dieser Inhalt unter genau diesem Namen
GAME_FILES = {digest for digest, _ in checksums(HERE.parent / "projects/rtzp08/dateien.sha1")}
TRANSLATED_OK = ("engine/wiicompiled/translator/tests/Translator.Tests/TranslatedBodyAbiTests.cs",)
SECRET = re.compile(rb"-----BEGIN [A-Z ]*PRIVATE KEY-----")
TRANSLATED = re.compile(rb"MKW_TRANSLATED_ENTRY\(func_8[0-9A-F]{7}\)")


def screenshot(name, data):
    """Bilder fuer die README: eigene Bildschirmfotos, nur JPEG bis 250 kB in docs/bilder"""
    return bool(re.fullmatch(r"docs/bilder/[a-z0-9_]+\.jpg", name)) and data[:3] == b"\xff\xd8\xff" and len(data) <= 250_000


def problems(name, data):
    digest = hashlib.sha1(data).hexdigest()
    binary_ok = (digest, name) in BINARY_OK
    if data and digest in GAME_FILES: yield "Datei von der Disc"
    if BAD_NAME.search(name): yield "verbotener Name"
    for offset, magic in MAGIC:
        if data[offset:offset + len(magic)] == magic: yield f"Spielformat {magic!r}"
    if len(data) > 0x100 and data[:4] == b"\0\0\1\0" and data[0x48:0x4a] == b"\x80\0": yield "sieht aus wie ein DOL"
    if len(data) > BIG and not binary_ok: yield f"zu gross ({len(data)} Byte)"
    if b"\0" in data[:8192] and not binary_ok and not screenshot(name, data): yield "unbekannte Binaerdatei"
    if SECRET.search(data): yield "privater Schluessel"
    if KEYS_KNOWN and schluessel.contains(data): yield "Wii-Schluessel"
    if name not in TRANSLATED_OK and TRANSLATED.search(data): yield "uebersetzter Spielcode"


def main():
    if "--install" in sys.argv:
        hook = Path(subprocess.check_output(["git", "rev-parse", "--git-path", "hooks/pre-commit"], text=True).strip())
        hook.write_text('#!/bin/sh\nexec python3 "$(git rev-parse --show-toplevel)/tools/check_repo.py"\n'); hook.chmod(0o755)
        print("Hook eingerichtet:", hook); return 0
    top = subprocess.check_output(["git", "rev-parse", "--show-toplevel"], text=True).strip()
    entries = []
    for item in subprocess.check_output(["git", "-C", top, "ls-files", "-s", "-z"]).split(b"\0"):
        if item:
            meta, name = item.split(b"\t", 1); mode, blob, _ = meta.split()
            if mode != b"160000": entries.append((blob, name.decode()))
    # Inhalt aus dem Index lesen, nicht aus dem Arbeitsordner: genau das wird committet.
    out = subprocess.run(["git", "-C", top, "cat-file", "--batch"], input=b"\n".join(b for b, _ in entries) + b"\n", stdout=subprocess.PIPE, check=True).stdout
    pos = found = 0
    for _, name in entries:
        end = out.index(b"\n", pos); size = int(out[pos:end].split()[2]); data = out[end + 1:end + 1 + size]; pos = end + 2 + size
        for reason in problems(name, data): print(f"{name}: {reason}"); found += 1
    print(f"{len(entries)} Dateien geprueft, {found} Funde"); return bool(found)


if __name__ == "__main__":
    sys.exit(main())
