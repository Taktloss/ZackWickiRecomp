#!/usr/bin/env python3
"""Sucht Double-Werte, deren volle Genauigkeit der Uebersetzer in Paired-Befehlen verlieren wuerde.

Aufruf: check_wide_paired.py <main.dol> <MAP.txt> [<modul.rso> <Ladeadresse> <Ordner mit func_*.cpp>]
Der Uebersetzer verfolgt echte Doubles nur innerhalb eines Blocks (CxxLinearCodeGenerator.WideScalar.cs).
Hier laeuft dieselbe Verfolgung ueber den ganzen Funktionsgraphen. Fehlerstellen sind Leser, bei denen der Wert
aus einem anderen Block kommt. lfd ausserhalb des Stapels zaehlt als moeglicher Double.
Grenze: Werte aus Funktionsargumenten, Rueckgaben und Stapelplaetzen werden nicht verfolgt.
"""
import bisect
import struct
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import make_function_map  # noqa: E402

MOVES = {40, 72, 136, 264}
MERGES = {528, 560, 592, 624}
COMPARES = {0, 32, 64, 96}


def step(word, wide, moved):
    """Ein Befehl: (verlustgefaehrdete Leser, wide danach, moved danach). Masken ueber die 32 FPR.
    wide: ps0 ist ein echter Double. moved: ein Paired-Kopierbefehl hat ihn weitergereicht."""
    op, d, a, b, c = word >> 26, word >> 21 & 31, word >> 16 & 31, word >> 11 & 31, word >> 6 & 31
    short, long = word >> 1 & 31, word >> 1 & 1023
    bit = 1 << d
    if op in (59, 63):
        if op == 63 and (short == 0 or long in (38, 70, 64, 134, 583, 711)):  # Vergleiche, FPSCR
            return (moved & (1 << a | 1 << b) if short == 0 else 0), wide, moved
        if op == 63 and long in MOVES:
            source = 1 << b
            return 0, wide | bit if wide & source else wide & ~bit, moved | bit if moved & source else moved & ~bit
        reads = 1 << b if op == 63 and long in (12, 14, 15) else 1 << a | (1 << c if short >= 23 and short not in (24, 26) else 0) | (
            1 << b if short != 25 else 0)
        single = op == 59 or long == 12
        return moved & reads, wide & ~bit if single else wide | bit, moved & ~bit
    if op == 4:
        if long in COMPARES: return wide & (1 << a | 1 << b), wide, moved
        if short in (6, 7) and long not in MERGES: return 0, wide & ~bit, moved & ~bit
        if long in MOVES: reads, move = 1 << b, True
        elif long in MERGES: reads, move = 1 << a | 1 << b, False
        elif short in (24, 26): reads, move = 1 << b, False
        elif short in (12, 13, 25): reads, move = 1 << a | 1 << c, False
        elif short in (18, 20, 21): reads, move = 1 << a | 1 << b, False
        else: reads, move = 1 << a | 1 << b | 1 << c, short == 23
        kept = move and wide & (reads if short != 23 or long in MOVES else 1 << b | 1 << c)
        return wide & reads, wide | bit if kept else wide & ~bit, moved | bit if kept else moved & ~bit
    if op in (48, 49, 56, 57): return 0, wide & ~bit, moved & ~bit
    if op in (50, 51): return 0, wide & ~bit if a == 1 else wide | bit, moved & ~bit
    if op in (52, 53, 54, 55): return moved & bit, wide, moved
    return 0, wide, moved


def targets(index, word):
    """(Folgebefehle, ist Aufruf)"""
    op = word >> 26
    if op == 18:
        jump = index + (((word & 0x3FFFFFC) ^ 0x2000000) - 0x2000000) // 4
        return ([index + 1], True) if word & 1 else ([jump], False)
    if op == 16:
        jump = index + (((word & 0xFFFC) ^ 0x8000) - 0x8000) // 4
        return ([index + 1], True) if word & 1 else ([index + 1, jump], False)
    if op == 19 and word >> 1 & 1023 in (16, 528):
        if word & 1: return [index + 1], True
        return ([] if word >> 21 & 0x14 == 0x14 else [index + 1]), False
    return [index + 1], False


def lost(words):
    """Indizes der Leser, deren Double-Operand nicht aus demselben Block stammt; dazu alle Double-Leser."""
    count = len(words)
    if not any(word >> 26 == 4 for word in words):
        return [], []
    leaders = {0}
    has_table = any(word in (0x4E800420,) for word in words)
    for index, word in enumerate(words):
        after, call = targets(index, word)
        if word >> 26 in (16, 18) or word >> 26 == 19 and word >> 1 & 1023 in (16, 528):
            leaders.add(index + 1)
            leaders.update(after)
    state, work = {0: (0, 0)}, [0]
    if has_table:  # Ziele von Sprungtabellen: jeder Block kann Einstieg sein
        for leader in leaders:
            if leader < count: state[leader] = (0, 0); work.append(leader)
    while work:
        index = work.pop()
        _, wide, moved = step(words[index], *state[index])
        after, call = targets(index, words[index])
        if call: wide, moved = wide & ~0x3FFF, moved & ~0x3FFF
        for follow in after:
            if 0 <= follow < count:
                old = state.get(follow)
                new = (wide, moved) if old is None else (old[0] | wide, old[1] | moved)
                if new != old: state[follow] = new; work.append(follow)
    bad, readers = [], []
    local = (0, 0)
    for index, word in enumerate(words):
        if index in leaders: local = (0, 0)
        if index in state:
            everywhere = step(word, *state[index])[0]
            here, *local = step(word, *local)
            if everywhere: readers.append(index)
            if everywhere & ~here: bad.append(index)
        # lfd merkt sich der Uebersetzer nicht: dort nur die gerundete Fassung
        if word >> 26 in (50, 51): local = (local[0] & ~(1 << (word >> 21 & 31)), local[1])
    return bad, readers


def main(dol_file, map_file, rso_file=None, base=None, folder=None):
    starts = [int(line.split()[0], 16) for line in open(map_file, encoding="utf-8")]
    parts = [(address, words) for address, words, code in make_function_map.sections(Path(dol_file).read_bytes()) if code]
    if rso_file:
        base, rso = int(base, 0), Path(rso_file).read_bytes()
        count, table = struct.unpack_from(">I", rso, 8)[0], struct.unpack_from(">I", rso, 12)[0]
        offset, size = max((struct.unpack_from(">2I", rso, table + 8 * i) for i in range(1, 3)), key=lambda s: s[1])
        parts.append((base + offset, struct.unpack_from(f">{size // 4}I", rso, offset)))
        starts += [at for path in Path(folder).glob("func_*.cpp") if (at := int(path.stem[5:13], 16)) >= base]
    starts = sorted(set(starts))
    checked = total = failures = 0
    for address, words in parts:
        end = address + 4 * len(words)
        mine = starts[bisect.bisect_left(starts, address):bisect.bisect_left(starts, end)]
        for start, stop in zip(mine, mine[1:] + [end]):
            bad, readers = lost(words[(start - address) // 4:(stop - address) // 4])
            checked += 1
            total += len(readers)
            failures += len(bad)
            for index in readers:
                print(f"{'VERLUST' if index in bad else 'verfolgt'} {start:08X} bei {start + index * 4:08X}")
    print(f"{checked} Funktionen, {total} Leser echter Doubles, davon {failures} ohne volle Genauigkeit")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]) if len(sys.argv) in (3, 6) else __doc__)
