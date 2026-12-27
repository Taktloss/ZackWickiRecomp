#!/usr/bin/env python3
"""Uebertraegt Funktionsnamen der US-Fassung (darkuni/zak-wiki-recomp, MIT) auf die EU-Fassung.

Aufruf: map_us_eu.py <symbols.txt USA> <symbols.txt Europa von dtk> <main.dol Europa> <Ausgabe>
Grundlage: gleiche Reihenfolge und gleiche Groessen der Funktionen. Lange gleiche Folgen sind Anker, der Rest bleibt offen.
Gegenprobe: Namen, die decomp-toolkit in der EU-Fassung unabhaengig vergeben hat.
Gleiche Groesse ist ein Indiz, kein Beweis. Vor jeder Ersatzfunktion den Code ansehen.
"""
import difflib
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_function_map  # noqa: E402

LINE = re.compile(r"(\S+) = \S+?:0x([0-9A-Fa-f]{8}); // type:function size:0x([0-9A-Fa-f]+)")
PLACEHOLDER = re.compile(r"^(fn|lbl|func|sub|dtor|ctor)_[0-9A-Fa-f]{8}$|_[0-9A-Fa-f]{8}$")


def functions(lines):
    return sorted((int(m[2], 16), int(m[3], 16), m[1]) for m in map(LINE.match, lines) if m)


def split_second_entries(rows, starts):
    """Trennt EU-Funktionen an Einspruengen, die make_function_map.py ergaenzt hat; die US-Liste hat sie schon getrennt."""
    result = []
    for address, size, name in rows:
        cuts = [address] + sorted(s for s in starts if address < s < address + size) + [address + size]
        result += [(a, b - a, name if a == address else f"fn_{a:08X}") for a, b in zip(cuts, cuts[1:])]
    return result


def align(us, eu):
    """[(US-Zeile, EU-Zeile)] fuer Funktionen in gleich langen, gleich grossen Folgen."""
    match = difflib.SequenceMatcher(None, [r[1] for r in us], [r[1] for r in eu], autojunk=False)
    return [(us[b.a + i], eu[b.b + i], b.size) for b in match.get_matching_blocks() for i in range(b.size)]


def main(us_file, eu_file, dol_file, target):
    us, eu = (functions(Path(p).read_text(encoding="utf-8").splitlines()) for p in (us_file, eu_file))
    dol = Path(dol_file).read_bytes()
    eu = split_second_entries(eu, make_function_map.second_entries({r[0] for r in eu}, dol))
    pairs = align(us, eu)
    print(f"USA {len(us)}, Europa {len(eu)}, zugeordnet {len(pairs)}, kuerzeste Folge {min(p[2] for p in pairs)}")
    rows, same, other, weak = [], 0, [], 0
    for (us_at, size, name), (eu_at, _, eu_name), run in pairs:
        if PLACEHOLDER.search(name): continue
        note = ""
        if not PLACEHOLDER.search(eu_name):
            if eu_name == name: same += 1; note = "bestaetigt"
            else: other.append((us_at, name, eu_at, eu_name)); note = f"WIDERSPRUCH dtk: {eu_name}"
        elif run < 8: weak += 1; note = "kurze Folge"
        rows.append(f"{us_at:08X} {eu_at:08X} {size:5X} {name}" + (f"  # {note}" if note else ""))
    print(f"{len(rows)} Namen, davon {same} durch dtk bestaetigt, {len(other)} im Widerspruch, {weak} nur aus kurzen Folgen")
    for row in other: print("  Widerspruch: %08X %s -> %08X %s" % row)
    head = ["# Zack & Wiki USA -> Europa: US-Adresse, EU-Adresse, Groesse, Name. Erzeugt von tools/map_us_eu.py.",
            "# Namen: darkuni/zak-wiki-recomp 4a1fee9 (MIT). Ohne Vermerk: nur nach Reihenfolge und Groesse zugeordnet."]
    Path(target).write_text("\n".join(head + rows) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]) if len(sys.argv) == 5 else __doc__)
