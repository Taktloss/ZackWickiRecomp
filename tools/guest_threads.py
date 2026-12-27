#!/usr/bin/env python3
"""Zeigt alle Spiel-Threads eines MEM1-Abbilds mit Zustand und Aufrufkette: guest_threads.py mem1.bin [symbols.txt]"""
import bisect
import re
import struct
import sys

STATES = {1: "bereit", 2: "laeuft", 4: "wartet", 8: "beendet"}


def main(image, symbols="work/dtk/symbols.txt"):
    memory = open(image, "rb").read()
    functions = sorted((int(m[2], 16), m[1]) for m in re.finditer(
        r"^(\S+) = \.\w+:0x(\w+); // type:function", open(symbols).read(), re.M))
    starts = [address for address, _ in functions]

    def word(address):
        offset = address - 0x80000000
        return struct.unpack_from(">I", memory, offset)[0] if 0 <= offset <= len(memory) - 4 else 0

    def name(address):
        i = bisect.bisect_right(starts, address) - 1
        return f"{functions[i][1]}+{address - functions[i][0]:X}" if i >= 0 else hex(address)

    thread, seen = word(0x800000DC), set()  # Kopf der Liste aller Threads
    while thread and thread not in seen:
        seen.add(thread)
        state = struct.unpack_from(">H", memory, thread - 0x80000000 + 0x2C8)[0]
        print(f"Thread {thread:08X} {STATES.get(state, state)} Prio {word(thread + 0x2D0)} "
              f"Warteschlange {word(thread + 0x2DC):08X} pc {name(word(thread + 0x198))} lr {name(word(thread + 0x84))}")
        frame = word(thread + 4)
        for _ in range(14):
            frame = word(frame)
            if not 0x80000000 < frame < 0x81800000:
                break
            print("   ", name(word(frame + 4)))
        thread = word(thread + 0x2FC)


if __name__ == "__main__":
    main(*sys.argv[1:])
