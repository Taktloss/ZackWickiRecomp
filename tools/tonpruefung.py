#!/usr/bin/env python3
"""Wertet eine Tonaufnahme aus (16 Bit, stereo): tonpruefung.py DATEI [RATE]
Aufnehmen: SDL_AUDIO_DRIVER=disk SDL_AUDIO_DISK_OUTPUT_FILE=$PWD/work/test_ton/ton.raw tools/run_game.sh foto …"""
import sys
import wave
import numpy as np

rate = int(sys.argv[2]) if len(sys.argv) > 2 else 48000
raw = np.fromfile(sys.argv[1], "<i2")
a = raw[:len(raw) // 2 * 2].reshape(-1, 2).astype(np.float32) / 32768
print(f"{len(a) / rate:.1f} s, Spitze {np.abs(a).max():.3f}, uebersteuerte Werte {(np.abs(a) > 0.9995).sum()}")
bars = " .:-=+*#%@"
rms = [np.sqrt((a[i:i + rate] ** 2).mean()) for i in range(0, len(a) - rate + 1, rate)]
print("Lautstaerke je Sekunde:", "".join(bars[min(9, int(r * 40))] for r in rms))
print("links/rechts gleich:", bool(np.allclose(a[:, 0], a[:, 1])))
# Aussetzer: 2 bis 100 ms exakte Stille mitten im Ton
quiet = np.abs(a).max(axis=1) < 1e-4
edge = np.flatnonzero(np.diff(np.r_[0, quiet, 0]))
gaps = 0
for s, e in zip(edge[::2], edge[1::2]):
    if rate * 0.002 < e - s < rate * 0.1:
        before, after = a[max(0, s - rate // 50):s], a[e:e + rate // 50]
        if len(before) and len(after) and min(np.abs(before).max(), np.abs(after).max()) > 0.02:
            gaps += 1
            if gaps <= 8: print(f"  Luecke bei {s / rate:.3f} s, {(e - s) * 1000 / rate:.1f} ms")
print("Aussetzer:", gaps)
# Knackser: ein Sprung, der weit ueber der Umgebung liegt
d2 = np.abs(np.diff(a.mean(axis=1), 2)); w = rate // 100
n = len(d2) // w; block = d2[:n * w].reshape(n, w)
med = np.median(block, axis=1)
click = np.flatnonzero((block.max(axis=1) > 0.15) & (block.max(axis=1) > 25 * (med + 1e-4)))
print("Knackser:", len(click), [round(float(c) / 100, 2) for c in click[:20]])
spec = np.abs(np.fft.rfft(a[:, 0])) ** 2; f = np.fft.rfftfreq(len(a), 1 / rate); tot = spec[1:].sum() or 1
print("Energie:", ", ".join(f"{lo}-{hi} Hz {100 * spec[(f > lo) & (f <= hi)].sum() / tot:.1f}%" for lo, hi in ((0, 60), (60, 300), (300, 2000), (2000, 8000), (8000, 16000), (16000, 24000))))
with wave.open(sys.argv[1].rsplit(".", 1)[0] + ".wav", "wb") as out:
    out.setnchannels(2); out.setsampwidth(2); out.setframerate(rate)
    out.writeframes(raw[:len(raw) // 2 * 2].tobytes())
