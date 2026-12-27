#!/usr/bin/env python3
"""Schreibt die Funktionsliste fuer den Uebersetzer: Symbole aus decomp-toolkit, ergaenzt um fehlende Ziele.

Aufruf: make_function_map.py <symbols.txt> <main.dol> <keine_funktionen.txt> <MAP.txt>
decomp-toolkit schlaegt kleine Funktionen (oft nur blr) manchmal dem Vorgaenger zu. Erreichbar sind sie nur
ueber Codezeiger in Daten oder lis/addi. Solche Ziele kommen als eigene Funktion dazu. Ausgenommen sind Marken
aus Sprungtabellen: Der Besitzer springt per bctr und laedt die Tabelle selbst.
Doppelte Einspruenge (Funktion beginnt mit "b" auf den naechsten Befehl) werden getrennt: decomp-toolkit fasst beide zusammen.
Nicht eindeutige Ziele muessen geprueft in keine_funktionen.txt stehen, sonst endet das Werkzeug mit Fehler.
"""
import bisect
import re
import struct
import sys

LINE = re.compile(r"(\S+) = \S+?:0x([0-9A-Fa-f]{8}); // type:function\b")
BCTR, BLR, B_NEXT = 0x4E800420, 0x4E800020, 0x48000004


def symbols(lines):
    found = {}
    for line in lines:
        match = LINE.match(line)
        if match:
            found.setdefault(int(match[2], 16), match[1])
    return found


def sections(dol):
    """(Adresse, Woerter, ist Code) je DOL-Abschnitt."""
    word = lambda at: struct.unpack_from(">I", dol, at)[0]
    result = []
    for index in range(18):
        offset, address, size = word(index * 4), word(0x48 + index * 4), word(0x90 + index * 4)
        if size:
            result.append((address, struct.unpack_from(f">{size // 4}I", dol, offset), index < 7))
    return result


def loaded_addresses(words):
    """Adressen, die eine Funktion mit lis und addi/ori bildet. Geht den Code der Reihe nach durch."""
    high, found = {}, set()
    for word in words:
        op, d, a, low = word >> 26, word >> 21 & 31, word >> 16 & 31, word & 0xFFFF
        signed = (low ^ 0x8000) - 0x8000
        if op == 15 and a == 0:
            high[d] = low << 16
            continue
        if op == 14 and a in high:
            found.add(high[a] + signed & 0xFFFFFFFF)
        elif op == 24 and d in high:
            found.add(high[d] | low)
        # Ueberschriebene Register vergessen; bei Op 31 vorsichtshalber Ziel und Quelle.
        if op in (7, 8, 12, 13, 14, 15) or 32 <= op <= 35 or 40 <= op <= 43:
            high.pop(d, None)
        elif 20 <= op <= 29:
            high.pop(a, None)
        elif op == 31:
            high.pop(d, None)
            high.pop(a, None)
        elif op == 46:
            high = {r: v for r, v in high.items() if r < d}
        elif op in (16, 18, 19) and word & 1:
            high = {r: v for r, v in high.items() if r > 12}
    return found


def missing_functions(known, dol):
    """Codezeiger auf Adressen, die weder Funktion noch Sprungmarke sind: {Ziel: erste Fundstelle}."""
    parts = sections(dol)
    code = [(address, words) for address, words, is_code in parts if is_code]
    starts = sorted(known)

    def in_code(value):
        return value & 3 == 0 and any(a <= value < a + 4 * len(w) for a, w in code)

    def owner(value):
        return starts[max(bisect.bisect_right(starts, value) - 1, 0)]

    def body(start):
        after = bisect.bisect_right(starts, start)
        for address, words in code:
            if address <= start < address + 4 * len(words):
                end = min(starts[after], address + 4 * len(words)) if after < len(starts) else address + 4 * len(words)
                return words[(start - address) // 4:(end - address) // 4]
        return ()

    tables = {}

    def is_label(place, target, pointers):
        start = owner(target)
        if start not in tables:
            words = body(start)
            tables[start] = loaded_addresses(words) if BCTR in words else set()
        while place - 4 in pointers and owner(pointers[place - 4]) == start:
            if place in tables[start]:
                return True
            place -= 4
        return place in tables[start]

    found = {}
    for address, words, is_code in parts:
        if is_code:
            continue
        pointers = {address + i * 4: w for i, w in enumerate(words) if in_code(w)}
        for place, target in pointers.items():
            if target not in known and not is_label(place, target, pointers):
                found.setdefault(target, place)
    for start in starts:
        for target in loaded_addresses(body(start)):
            if in_code(target) and target not in known:
                found.setdefault(target, start)
    return found


def previous_word(dol, target):
    for address, words, is_code in sections(dol):
        if is_code and address < target < address + 4 * len(words):
            return words[(target - address) // 4 - 1]
    return None


def ends_flow(word):
    """Nach diesem Befehl laeuft der Code nicht weiter: blr, bctr, rfi oder unbedingtes b."""
    return word in (None, BLR, BCTR, 0x4C000064, 0) or word >> 26 == 18 and not word & 1


def second_entries(known, dol):
    """Zweite Einspruenge hinter "b naechster Befehl" am Funktionsanfang: {Ziel: erster Einsprung}."""
    found = {}
    for address, words, is_code in sections(dol):
        for index, word in enumerate(words[:-1] if is_code else ()):
            here = address + 4 * index
            if word == B_NEXT and (here in known or here in found) and here + 4 not in known:
                found[here + 4] = here
    return found


def function_map(lines, dol, excluded=()):
    known = symbols(lines)
    extra, doubtful = second_entries(known, dol), {}
    known.update({target: f"fn_{target:08X}" for target in extra})
    for target, place in missing_functions(known, dol).items():
        if target not in excluded:
            (extra if ends_flow(previous_word(dol, target)) else doubtful)[target] = place
    known.update({target: f"fn_{target:08X}" for target in extra})
    return [f"{address:08x} {name}" for address, name in sorted(known.items())], extra, doubtful


def main(symbol_file, dol_file, excluded_file, map_file):
    with open(excluded_file, encoding="utf-8") as source:
        excluded = {int(line.split()[0], 16) for line in source if line.strip() and not line.startswith("#")}
    with open(symbol_file, encoding="utf-8") as source, open(dol_file, "rb") as binary:
        rows, extra, doubtful = function_map(source, binary.read(), excluded)
    if len(rows) == len(extra):
        return "keine Funktionen gefunden"
    for target, place in sorted(extra.items()):
        print(f"ergaenzt {target:08X}, Fundstelle {place:08X}")
    for target, place in sorted(doubtful.items()):
        print(f"UNKLAR {target:08X}, Zeiger bei {place:08X}: mitten im Code")
    if doubtful:
        return "Unklare Ziele pruefen und als Symbol oder in keine_funktionen.txt eintragen"
    with open(map_file, "w", encoding="utf-8") as target:
        target.write("\n".join(rows) + "\n")
    print(f"{len(rows)} Funktionen, {len(extra)} ergaenzt")
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]) if len(sys.argv) == 5 else __doc__)
