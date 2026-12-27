#!/usr/bin/env python3
"""Sucht in einer Bildfolge Einzelbilder, deren Helligkeit stark von beiden Nachbarn abweicht: flicker_eval.py ORDNER"""
import glob, subprocess, sys


def outliers(mean, limit=0.04):
    result = []
    for i in range(1, len(mean) - 1):
        a, b = mean[i] - mean[i - 1], mean[i] - mean[i + 1]
        if min(abs(a), abs(b)) > limit and a * b > 0: result.append(i)
    return result


if __name__ == "__main__":
    files = sorted(glob.glob(sys.argv[1] + "/*.png"))
    out = subprocess.run(["magick", *files, "-alpha", "off", "-resize", "64x36!", "-format", "%[fx:mean]\\n", "info:"],
                         capture_output=True, text=True, check=True).stdout.split()
    mean = [float(x) for x in out]
    assert len(mean) == len(files) > 2, (len(mean), len(files))
    bad = outliers(mean)
    print(f"{len(mean)} Bilder, Helligkeit {min(mean):.3f} bis {max(mean):.3f}, Ausreisser: {len(bad)}")
    for i in bad[:20]: print(files[i], round(mean[i], 3))
