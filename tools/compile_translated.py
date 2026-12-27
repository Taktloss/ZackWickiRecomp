#!/usr/bin/env python3
"""Kompiliert den gesamten uebersetzten Code gebuendelt und prueft das Ergebnis.

Aufruf: compile_translated.py <Projektausgabe, z. B. work/rtzp08> [Jobs] [<modul.rso> <Ladeadresse>]
Belegt: Jede Funktion aus <Projektausgabe>/MAP.txt und jede im Modul erkennbare Funktion ist uebersetzt,
kompiliert und liegt genau einmal in den Objektdateien. Es wird nichts gestartet.
"""
import bisect
import re
import struct
import subprocess
import sys
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

RUNTIME = Path(__file__).resolve().parent.parent / "engine/wiicompiled/runtime/include"
# Dieselben Schalter wie runtime/cmake/PublicProducts.cmake fuer uebersetzten Code.
FLAGS = ["-std=c++20", "-O2", "-march=x86-64-v3", "-fno-fast-math", "-ffp-contract=off", "-fdenormal-fp-math=dynamic",
         "-fno-slp-vectorize", "-w"]
BATCH = 50


def module_functions(rso):
    """Funktionsanfaenge im Modul als Dateioffsets, nur aus RSO-Tabellen: Exporte, Rufziele, Codezeiger.
    Codezeiger auf Marken einer Sprungtabelle zaehlen nicht: Neben ihnen steht eine weitere Marke derselben Funktion."""
    word = lambda at: struct.unpack_from(">I", rso, at)[0]
    sections = [struct.unpack_from(">2I", rso, word(0x0C) + 8 * i) for i in range(word(0x08))]
    code = max(range(1, 3), key=lambda i: sections[i][1])
    text, size = sections[code]
    found, pointers = set(), {}
    for at, info, addend in struct.iter_unpack(">3I", rso[word(0x30):word(0x30) + word(0x34)]):
        if info >> 8 != code: continue
        if info & 255 == 10:
            if word(at) & 1: found.add(text + addend)
        elif info & 255 in (1, 4): pointers[at] = text + addend
    for _, offset, section, _ in struct.iter_unpack(">4I", rso[word(0x40):word(0x40) + word(0x44)]):
        if section == code: found.add(text + offset)
    in_text = lambda at: text <= at < text + size
    solid = sorted(found)
    owner = lambda at: solid[max(bisect.bisect_right(solid, at) - 1, 0)]
    for at, target in pointers.items():
        if target in found: continue
        near = [pointers[n] for n in (at - 4, at + 4) if n in pointers and pointers[n] not in found]
        before = word(target - 4) if target > text else 0
        ends = before in (0x4E800020, 0x4E800420, 0) or before >> 26 == 18 and not before & 1
        if ends and (in_text(at) or not any(owner(n) == owner(target) for n in near)):
            found.add(target)
    return found


def expected_functions(root, module):
    wanted = {int(line.split()[0], 16) for line in (root / "MAP.txt").read_text().splitlines()}
    if module:
        wanted |= {int(module[1], 0) + at for at in module_functions(Path(module[0]).read_bytes())}
    return wanted


def compile_batch(job):
    source, target, includes = job
    run = subprocess.run(["clang++", *FLAGS, *includes, "-c", str(source), "-o", str(target)],
                         capture_output=True, text=True)
    return source, run.returncode, run.stderr


def main(root, jobs, module=()):
    root = root.resolve()
    functions = sorted((root / "generated/functions").glob("func_*.cpp"))
    if not functions:
        sys.exit("keine uebersetzten Funktionen gefunden")
    wanted = expected_functions(root, module)
    if not module:
        print("HINWEIS: ohne <modul.rso> <Ladeadresse> wird die Vollstaendigkeit des Moduls nicht geprueft")
    absent = sorted(wanted - {int(path.stem[5:13], 16) for path in functions})
    print(f"erwartet: {len(wanted)} Funktionen, nicht uebersetzt: {len(absent)} {[f'{at:08X}' for at in absent[:10]]}")
    if absent:
        return 1
    out = root / "batch"
    out.mkdir(exist_ok=True)
    includes = [f"-I{RUNTIME}", f"-I{RUNTIME / 'guest_abi'}", f"-I{root / 'generated'}"]
    work = []
    for start in range(0, len(functions), BATCH):
        source = out / f"b{start // BATCH:04d}.cpp"
        source.write_text("".join(f'#include "{path}"\n' for path in functions[start:start + BATCH]))
        work.append((source, source.with_suffix(".o"), includes))

    began = time.time()
    failed = []
    with ThreadPoolExecutor(jobs) as pool:
        for source, code, errors in pool.map(compile_batch, work):
            if code:
                failed.append(source)
                print(f"FEHLER {source.name}\n{errors[:2000]}")
    print(f"{len(functions)} Funktionen, {len(work)} Buendel, {len(failed)} fehlgeschlagen, {time.time() - began:.0f} s")
    if failed:
        return 1

    defined, needed, twice = set(), set(), set()
    listing = subprocess.run(["nm", "-P", *(str(job[1]) for job in work)], capture_output=True, text=True, check=True)
    for line in listing.stdout.splitlines():
        parts = line.split()
        if len(parts) < 2 or len(parts[1]) != 1:
            continue
        if parts[1] == "U":
            needed.add(parts[0])
        elif parts[1] in "TDBR":
            if parts[0] in defined:
                twice.add(parts[0])
            defined.add(parts[0])
    wanted = {path.stem[5:].upper() for path in functions}
    found = {m[1].upper() for name in defined if (m := re.search(r"func_([0-9A-Fa-f]{8})", name))}
    missing = sorted(wanted - found)
    open_guest = sorted(n for n in needed - defined if re.search(r"func_[0-9A-Fa-f]{8}", n))
    open_host = sorted(n for n in needed - defined if n not in open_guest)
    print(f"ohne Symbol: {len(missing)} {missing[:5]}")
    print(f"doppelt: {len(twice)} {sorted(twice)[:5]}")
    print(f"offene Spielfunktionen: {len(open_guest)} {open_guest[:5]}")
    print(f"offene Laufzeitsymbole: {len(open_host)}")
    (root / "open_symbols.txt").write_text("\n".join(open_host) + "\n")
    return 1 if missing or twice or open_guest else 0


if __name__ == "__main__":
    if len(sys.argv) not in (2, 3, 5):
        sys.exit(__doc__)
    sys.exit(main(Path(sys.argv[1]), int(sys.argv[2]) if len(sys.argv) > 2 else 8, sys.argv[3:]))
