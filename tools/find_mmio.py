#!/usr/bin/env python3
"""Listet Spielfunktionen, die Hardwareregister (CC00xxxx, CD00xxxx) ansprechen und nicht ersetzt sind.

Aufruf im Projektordner: find_mmio.py [Region]
Jede davon bricht zur Laufzeit ab, sobald sie laeuft ("MMIO read blocked"). CC008000 (GX-Schreibpuffer) zaehlt nicht mit.
Ersetzt heisst: Die Regionstabelle ordnet der Funktion eine angemeldete Ersatzfunktion zu.
"""
import glob, re, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_function_map

RUNTIME = Path(__file__).resolve().parent.parent / "engine/wiicompiled/runtime"


def replaced(region):
    rows = [(int(a, 16), int(b, 16), int(d, 16) if s == "+" else -int(d, 16)) for r, a, b, s, d in re.findall(
        r"MKW_REGION_RANGE\((\w+), (\w+), (\w+), ([+-])0x(\w+)\)", (RUNTIME / "include/guest_abi/guest_versions.inc").read_text()) if r == region]
    own, result = {"Rtzp08": "E", "Rzzp8p": "F"}[region], set()
    for f in glob.glob(str(RUNTIME / "src/**/*.cpp"), recursive=True):
        for a in re.findall(r"(?:PPC_NATIVE\w*|REGISTER_NATIVE_FUNCTION)\(\s*(?:0x)?([0-9A-Fa-f]{8})\s*,", open(f, errors="ignore").read()):
            if a[0].upper() == own: result.add(int("8" + a[1:], 16))
            result |= {int(a, 16) + d for x, y, d in rows if x <= int(a, 16) <= y}
    return result


def registers(words):
    """Hardwareregister, die ein Stueck Code anspricht."""
    hi, found = {}, set()
    for w in words:
        op, d, a, low = w >> 26, w >> 21 & 31, w >> 16 & 31, w & 0xFFFF
        signed = (low ^ 0x8000) - 0x8000
        if op == 15 and a == 0: hi[d] = low << 16; continue
        if (32 <= op <= 55 or op in (14, 24)) and (d if op == 24 else a) in hi:
            value = hi[d] | low if op == 24 else hi[a] + signed
            if value >> 16 in (0xCC00, 0xCD00, 0xCD80) and value & 0xFFFF != 0x8000: found.add(value)
            if op in (14, 24): hi[a if op == 24 else d] = value & 0xFFFF0000; continue
        if op in (32, 33, 34, 35, 40, 41, 42, 43, 7, 8, 12, 13, 14): hi.pop(d, None)
    return found


if __name__ == "__main__":
    region = sys.argv[1] if len(sys.argv) > 1 else "Rtzp08"
    done, names = replaced(region), {}
    for line in open("projects/rtzp08/sdk_map.txt"):
        if line[0] != "#": parts = line.split(); names[int(parts[1], 16)] = parts[3]
    code = [(a, w) for a, w, is_code in make_function_map.sections(open("work/disc/sys/main.dol", "rb").read()) if is_code]
    starts = sorted(int(line.split()[0], 16) for line in open("work/rtzp08/MAP.txt"))
    for start, end in zip(starts, starts[1:] + [starts[-1] + 4]):
        for base, words in code:
            if base <= start < base + 4 * len(words) and start not in done:
                found = registers(words[(start - base) // 4:(end - base) // 4])
                if found: print(f"{start:08X} {names.get(start, ''):32} {' '.join(f'{x:08X}' for x in sorted(found))}")
