#!/usr/bin/env python3
"""Sucht in einem Film kurze Fehlbilder: flicker_eval.py FILM ORDNER_FUER_TREFFER

Jedes Bild wird in 32 x 18 Kacheln geteilt. Ein Treffer ist eine Kachel, die ein bis drei Bilder lang in dieselbe
Richtung ausschlaegt, waehrend das Bild davor und danach zueinander passen. So fallen auch Fehler in Bildteilen auf."""
import shutil, subprocess, sys
from pathlib import Path
import numpy as np

W, H, TX, TY = 160, 90, 32, 18


def tiles(rgb):
    """Bilder (n, H, W, 3) -> mittlere Farbe je Kachel (n, TY, TX, 3); ohne die FPS-Anzeige oben rechts"""
    f = rgb.astype(np.float32)
    f[:, :10, 140:] = 0
    return f.reshape(len(f), TY, H // TY, TX, W // TX, 3).mean((2, 4))


def flashes(t, limit=8.0, longest=3):
    """Liste (erstes Bild, Laenge, Zahl der Kacheln). limit in Helligkeitsstufen von 255."""
    hits = {}
    for k in range(1, longest + 1):
        for i in range(1, len(t) - k):
            before, after = t[i - 1], t[i + k]
            up, down = t[i:i + k] - before, t[i:i + k] - after
            size = np.minimum(np.abs(up), np.abs(down)).min(0) * (up * down > 0).all(0)
            count = int((size - 1.5 * np.abs(before - after) > limit).any(-1).sum())
            if count and i not in hits: hits[i] = (i, k, count)
    return sorted(hits.values())


if __name__ == "__main__":
    film, target = sys.argv[1], Path(sys.argv[2])
    raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", film, "-vf", f"scale={W}:{H}:flags=area", "-pix_fmt", "rgb24",
                          "-fps_mode", "passthrough", "-f", "rawvideo", "-"], capture_output=True, check=True).stdout
    t = tiles(np.frombuffer(raw, np.uint8).reshape(-1, H, W, 3))
    mean = t.mean((1, 2, 3))
    hits = flashes(t)
    print(f"{len(t)} Bilder, Helligkeit {mean.min():.0f} bis {mean.max():.0f}, Treffer: {len(hits)}")
    print("Helligkeit jedes 60. Bilds:", *[round(float(x)) for x in mean[::60]])
    shutil.rmtree(target, ignore_errors=True)
    target.mkdir(parents=True)
    for i, k, count in sorted(hits, key=lambda h: -h[2])[:10]:
        print(f"  Bild {i}, {k} lang, {count} von {TX * TY} Kacheln, Helligkeit", *[round(float(x), 1) for x in mean[max(0, i - 1):i + k + 2]])
        subprocess.run(["ffmpeg", "-loglevel", "error", "-y", "-i", film, "-vf", f"select=between(n\\,{i - 1}\\,{i + k}),scale=640:-1,tile={k + 2}x1",
                        "-frames:v", "1", str(target / f"bild_{i:05d}.png")], check=True)
