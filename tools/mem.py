#!/usr/bin/env python3
"""Liest den Spielspeicher eines eigenen Testlaufs: mem.py ORDNER ADRESSE [ANZAHL_BYTES]   (Ausgabe hex, je Zeile 16 Bytes)"""
import os, struct, sys

HOST = 0x100000000000


class Guest:
    def __init__(self, folder):
        pid = int(open(folder + "/pid").read())
        assert os.readlink(f"/proc/{pid}/exe").startswith(os.getcwd()), "fremder Prozess"
        self.f = open(f"/proc/{pid}/mem", "rb", 0)

    def read(self, a, n):
        self.f.seek(HOST + a)
        return self.f.read(n)

    def u32(self, a): return struct.unpack(">I", self.read(a, 4))[0]


if __name__ == "__main__":
    a, n = int(sys.argv[2], 16), int(sys.argv[3], 0) if len(sys.argv) > 3 else 64
    d = Guest(sys.argv[1]).read(a, n)
    for i in range(0, n, 16): print(f"{a + i:08X} ", " ".join(d[j:j + 4].hex() for j in range(i, min(i + 16, n), 4)))
