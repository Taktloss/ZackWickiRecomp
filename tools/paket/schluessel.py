#!/usr/bin/env python3
"""Nimmt die Wii-Schluessel aus nodtool. Aufruf: schluessel.py <nodtool> <Ausgabe>

Die Schluessel stehen im Quelltext von nod (ref/nod) und werden von dort gelesen, nie hier notiert. Der eine, den europaeische
Discs brauchen, wird durch PLATZ ersetzt, die uebrigen durch Nullen. Die Einrichtung (Schluessel.cs) setzt an PLATZ den Schluessel
aus einer Datei des Spielers ein, in einer Kopie auf dessen Rechner.
"""
import re, sys
from pathlib import Path

PLATZ = b"ZackWiki-Platz-0"
QUELLE = Path(__file__).resolve().parent.parent.parent / "ref/nod/nod/src/disc/wii.rs"


def keys():
    """Alle Schluessel aus nod, der gewoehnliche zuerst"""
    text, found = QUELLE.read_text(encoding="utf-8"), []
    for name in ("RETAIL_COMMON_KEYS", "DEBUG_COMMON_KEYS"):
        block = re.search(rf"static {name}: \[KeyBytes; 3\] = \[(.*?)\n\];", text, re.S)[1]
        found += [bytes(int(v, 16) for v in re.findall(r"0x([0-9a-fA-F]{2})", row)) for row in re.findall(r"\[(.*?)\]", block, re.S)]
    if len(found) != 6 or any(len(key) != 16 for key in found): raise SystemExit(f"{QUELLE}: Schlüssel nicht erkannt")
    return found


def contains(data):
    """Steht einer der Schluessel darin, als Bytes oder als Hexzahlen (auch mit 0x, Komma und Leerraum)?"""
    if not contains.keys: contains.keys = [(key, key.hex().encode()) for key in keys()]
    if any(key in data for key, _ in contains.keys): return True
    if not re.search(rb"[0-9a-fA-F]{2}", data): return False
    plain = re.sub(rb"0x|\\x|[\s,;:]", b"", data.lower())
    return any(text in plain for _, text in contains.keys)
contains.keys = []


def strip(data):
    for index, key in enumerate(keys()):
        if data.count(key) != 1: raise SystemExit(f"Schlüssel {index} steht {data.count(key)}-mal im Programm, erwartet: einmal")
        data = data.replace(key, bytes(16) if index else PLATZ)
    return data


if __name__ == "__main__":
    if len(sys.argv) != 3: sys.exit(__doc__)
    Path(sys.argv[2]).write_bytes(strip(Path(sys.argv[1]).read_bytes()))
    Path(sys.argv[2]).chmod(0o755)
