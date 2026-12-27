#!/usr/bin/env python3
"""Prueft unabhaengig vom Uebersetzer, dass jede Sprungtabelle der main.dol vollstaendig uebersetzt ist.

Aufruf: check_jump_tables.py <main.dol> <MAP.txt> <Ordner mit func_*.cpp>
Eine Tabelle ist: cmplwi (Grenze), lwzx, mtctr, bctr. Tabellenadresse und Grenze kommen hier direkt aus dem Maschinencode.
Jedes Ziel muss als "case" im erzeugten Code stehen, sonst bricht das Spiel dort erst zur Laufzeit ab.
lwzx nach r12 ist meist ein Aufruf ueber eine Tabelle von Funktionszeigern, kann aber auch eine Sprungtabelle sein. Als Zeigeraufruf gilt
er nur, wenn keine Tabelle bestimmbar ist oder ihr erster Eintrag ein Funktionsanfang ist. Solche Stellen werden aufgelistet.
"""
import bisect
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_function_map  # noqa: E402

BCTR = 0x4E800420


def signed(value): return (value & 0xFFFF ^ 0x8000) - 0x8000


def tables(words, start):
    """[(Adresse des bctr, Tabellenadresse oder None, Grenze oder None, ueber r12)] einer Funktion."""
    result = []
    for index, word in enumerate(words):
        if word != BCTR: continue
        # mtctr rS, davor lwzx rS,rA,rB
        source = next((w >> 21 & 31 for w in reversed(words[max(0, index - 6):index]) if w & 0xFC1FFFFF == 0x7C0903A6), None)
        load = next((i for i in range(index - 1, max(-1, index - 12), -1)
                     if words[i] >> 26 == 31 and words[i] >> 1 & 1023 == 23 and words[i] >> 21 & 31 == source), None)
        if load is None: continue
        base, offset, table = words[load] >> 16 & 31, 0, None
        for word in reversed(words[:load]):
            op, d, a = word >> 26, word >> 21 & 31, word >> 16 & 31
            if op == 14 and a and d == base: base, offset = a, offset + signed(word)
            elif op == 15 and not a and d == base:
                table = ((word & 0xFFFF) << 16) + offset & 0xFFFFFFFF
                break
        bound = next((w & 0xFFFF for w in reversed(words[:load]) if w >> 26 == 10), None)
        result.append((start + 4 * index, table, bound, source == 12))
    return result


def check(dol, starts, read_code):
    """Liefert (Anzahl Tabellen, Anzahl Ziele, Fehlertexte, Zeigeraufrufe)."""
    parts, errors, count, total = make_function_map.sections(dol), [], 0, 0
    calls, known = [], set(starts)

    def words(begin, end):
        for address, data, _ in parts:
            if address <= begin < address + 4 * len(data):
                return data[(begin - address) // 4:(end - address) // 4]
        return ()

    for index, start in enumerate(starts):
        found = tables(words(start, starts[index + 1] if index + 1 < len(starts) else start + 0x10000), start)
        if not found: continue
        cases = {int(c, 16) for c in re.findall(r"case 0x([0-9A-Fa-f]{8})u:", read_code(start))}
        for place, table, bound, via_r12 in found:
            first = words(table, table + 4) if table is not None else ()
            if via_r12 and (not first or first[0] in known):
                calls.append(place)
                continue
            count += 1
            if table is None or bound is None:
                errors.append(f"{place:08X} in {start:08X}: Tabelle oder Grenze nicht bestimmbar")
                continue
            targets = words(table, table + 4 * (bound + 1))
            total += len(targets)
            missing = sorted(set(targets) - cases)
            if len(targets) != bound + 1 or missing:
                errors.append(f"{place:08X} in {start:08X}: {len(missing)} von {bound + 1} Zielen fehlen, "
                              f"zuerst {[f'{m:08X}' for m in missing[:3]]}")
    return count, total, errors, calls


def main(dol_file, map_file, folder):
    starts = sorted(int(line.split()[0], 16) for line in Path(map_file).read_text().splitlines())
    count, total, errors, calls = check(Path(dol_file).read_bytes(), starts,
                                 lambda start: (Path(folder) / f"func_{start:08X}.cpp").read_text())
    print(f"{count} Sprungtabellen mit {total} Zielen, {len(errors)} Fehler")
    print(f"Aufrufe ueber Zeigertabellen (keine Sprungtabellen): {[f'{c:08X}' for c in calls]}")
    print("\n".join(errors))
    return 1 if errors or not count else 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]) if len(sys.argv) == 4 else __doc__)
