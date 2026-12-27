#!/usr/bin/env python3
"""Sucht Warteschleifen: kurze Schleifen, die nur lesen und deren Ausgang allein von fremdem Speicher abhaengt.

Clang darf solche Schleifen entfernen, und niemand stellt in ihnen Wecker oder Interrupts zu. Jeder Fund braucht
einen Ersatz in der Laufzeit. Aufruf: find_spin_loops.py main.dol [modul.rso Adresse]
"""
import struct
import sys

LOADS = {32, 34, 40, 42}  # lwz lbz lhz lha
MAX_LEN = 16


def text_sections(path, base=None):
    data = open(path, "rb").read()
    if base is None:
        words = struct.unpack(">54I", data[:216])
        for i in range(7):
            if words[36 + i]:
                yield words[18 + i], data[words[i]:words[i] + words[36 + i]]
        return
    count, table = struct.unpack(">2I", data[8:16])
    for i in range(count):
        offset, size = struct.unpack(">2I", data[table + 8 * i:table + 8 * i + 8])
        if offset & 1 and size:
            offset &= ~1
            yield base + offset, data[offset:offset + size]


def is_spin(body):
    """body: Befehle vom Schleifenkopf bis zum Ruecksprung. Wahr, wenn nur fester Speicher den Ausgang bestimmt."""
    written, loads = set(), []
    for x in body[:-1]:
        op, rt, ra, xo = x >> 26, x >> 21 & 31, x >> 16 & 31, x >> 1 & 0x3FF
        if op in LOADS:
            loads.append(ra)
            written.add(rt)
        elif op in (10, 11) or (op == 31 and xo in (0, 32)) or x == 0x60000000:
            pass  # Vergleich, nop
        elif op in (20, 21, 28, 29):
            written.add(ra)  # rlwimi, rlwinm, andi., andis.
        elif op == 31 and xo in (26, 28, 444, 922, 954):
            written.add(ra)  # cntlzw, and, or, extsh, extsb
        elif op in (12, 13, 14, 15) and ra != rt:
            written.add(rt)  # addic, addi, addis mit anderem Ziel
        else:
            return False
    return bool(loads) and not any(r in written for r in loads)


def find(code, address):
    words = struct.unpack(">%dI" % (len(code) // 4), code[:len(code) // 4 * 4])
    for i, x in enumerate(words):
        op = x >> 26
        if op == 16 and not x & 3 and x >> 23 & 1:  # bc ohne CTR
            back = ((x & 0xFFFC) ^ 0x8000) - 0x8000
        elif op == 18 and not x & 3:
            back = ((x & 0x3FFFFFC) ^ 0x2000000) - 0x2000000
        else:
            continue
        if -4 * MAX_LEN <= back < 0 and i + back // 4 >= 0 and is_spin(words[i + back // 4:i + 1]):
            yield address + 4 * i + back, address + 4 * i


def main():
    sections = list(text_sections(sys.argv[1]))
    if len(sys.argv) > 3:
        sections += text_sections(sys.argv[2], int(sys.argv[3], 16))
    total = 0
    for address, code in sections:
        for start, end in find(code, address):
            total += 1
            print("%08X bis %08X" % (start, end))
    print("%d Warteschleifen" % total)


if __name__ == "__main__":
    main()
