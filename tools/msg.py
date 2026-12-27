#!/usr/bin/env python3
"""Texte des Spiels nachschlagen: msg.py <Muster für Kennung oder Text> [GER|ENG|FRN|ITA|SPA|JPN]. Liest nur work/disc, schreibt nichts."""
import re, struct, sys


def messages(language="GER", folder="work/disc/files/Message"):
    names = re.findall(r"^\s*(MSGID_\w+)\s*,", open(f"{folder}/MessageId.H", encoding="shift_jis", errors="replace").read(), re.M)
    d = open(f"{folder}/msg{language}.dat", "rb").read()
    assert d[:4] == b"TRES", "unbekannter Aufbau"
    count, start = struct.unpack_from(">I", d, 4)[0], 16
    base = start + count * 16
    for i in range(count):
        offset = base + struct.unpack_from(">I", d, start + i * 16)[0]
        text = d[offset:d.index(b"\0", offset)].decode("shift_jis" if language == "JPN" else "utf-8", "replace")
        yield (names[i] if i < len(names) else f"#{i}"), text.replace("<L>", " / ")


if __name__ == "__main__":
    pattern = re.compile(sys.argv[1], re.I)
    for name, text in messages(*sys.argv[2:3]):
        if pattern.search(name) or pattern.search(text): print(f"{name[6:]:26} {text}")
