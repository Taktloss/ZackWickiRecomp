#!/usr/bin/env python3
"""Liest laufend, was die Eingabe im Spiel ankommt: pointer_probe.py ORDNER SEK
Nimmt den eigenen Testlauf aus ORDNER/pid. Zeigt je 0,5 s den Zustand von KPAD Kanal 0 (0x80638908):
Tasten, Beschleunigung, Zeiger, waagerechte Achse, Zahl der gesehenen Punkte (dpd_valid_fg)."""
import os, struct, sys, time

HOST = 0x100000000000  # dort beginnt der Spielspeicher im Prozess, Spieladresse kommt dazu
BASE = 0x80638908


if __name__ == "__main__":
    pid = int(open(sys.argv[1] + "/pid").read())
    assert os.readlink(f"/proc/{pid}/exe").startswith(os.getcwd()), "fremder Prozess"
    start = time.time()
    while time.time() - start < float(sys.argv[2]):
        try:
            with open(f"/proc/{pid}/mem", "rb", 0) as mem:
                mem.seek(HOST + BASE)
                d = mem.read(0x60)
        except OSError: d = b""
        if len(d) == 0x60:
            f = lambda o: struct.unpack_from(">f", d, o)[0]
            print(f"{time.time() - start:5.1f} s  Tasten {struct.unpack_from('>I', d)[0]:05X}  Beschl. {f(12):+.2f} {f(16):+.2f} {f(20):+.2f}  "
                  f"Zeiger {f(0x20):+.3f} {f(0x24):+.3f}  Achse {f(0x34):+.2f} {f(0x38):+.2f}  Punkte {d[0x5E]}", flush=True)
        time.sleep(0.5)
