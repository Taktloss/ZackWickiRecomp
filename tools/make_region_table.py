#!/usr/bin/env python3
"""Traegt Zack & Wiki (Rtzp08) in die Adresstabelle der Laufzeit ein.

Aufruf im Projektordner: make_region_table.py
Quellen: projects/rtzp08/natives_map.txt (Funktionen, aus match_sdk.py), sdk_data.txt (Variablen), nicht_ersetzen.txt
(Funktionen, die trotz Zuordnung uebersetzt laufen). Ersetzt den markierten Block in guest_versions.inc.
"""
import re, sys
P = "projects/rtzp08/"; INC = "engine/wiicompiled/runtime/include/guest_abi/guest_versions.inc"
A, B = "// BEGIN Rtzp08 (tools/make_region_table.py)\n", "// END Rtzp08\n"

def lines(name):
    for l in open(P + name, encoding="utf-8"):
        if l.strip() and l[0] != "#": yield l.split(None, 3)

def build(functions, data, skip):
    rows = [(int(a, 16), int(a, 16), int(b, 16)) for a, b, *_ in functions if b[0] != "-" and int(a, 16) not in skip]
    rows += [(int(a, 16), int(b, 16), int(c, 16)) for a, b, c, *_ in data]
    rows.sort()
    for x, y in zip(rows, rows[1:]):
        if x[1] >= y[0]: raise ValueError("Ueberschneidung bei %08X und %08X" % (x[0], y[0]))
    targets = sorted((c, c + b - a) for a, b, c in rows)
    for x, y in zip(targets, targets[1:]):
        if x[1] >= y[0]: raise ValueError("Doppeltes Ziel bei %08X" % y[0])
    return "".join("MKW_REGION_RANGE(Rtzp08, %08X, %08X, %s0x%X)\n" % (a, b, "-" if c < a else "+", abs(c - a)) for a, b, c in rows)

if __name__ == "__main__":
    skip = {int(l[0], 16) for l in lines("nicht_ersetzen.txt")}
    unknown = skip - {int(l[0], 16) for l in lines("natives_map.txt")}
    if unknown: sys.exit("nicht_ersetzen.txt nennt unbekannte Adressen: " + ", ".join("%08X" % a for a in sorted(unknown)))
    block = build(lines("natives_map.txt"), lines("sdk_data.txt"), skip)
    s = open(INC, encoding="utf-8").read()
    s = re.sub(re.escape(A) + ".*?" + re.escape(B), "", s, flags=re.S).rstrip("\n") + "\n\n"
    # Nur bei echter Aenderung schreiben: ein neuer Zeitstempel laesst fast das ganze Programm neu bauen.
    if s + A + block + B != open(INC, encoding="utf-8").read(): open(INC, "w", encoding="utf-8").write(s + A + block + B)
    print(block.count("\n"), "Zeilen eingetragen")
