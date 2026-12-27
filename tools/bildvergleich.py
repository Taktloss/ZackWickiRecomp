#!/usr/bin/env python3
"""Vergleicht einen eigenen Testlauf (tools/run_game.sh foto) mit Dolphin (tools/dolphin_lauf.sh), beide auf 854x480.

  bildvergleich.py aufnehmen work/test_X NAME SEKUNDEN     alle 0,4 s ein Bild nach work/test_X/NAME, in beiden Laeufen gleichzeitig starten
  bildvergleich.py schnitte UNSER DOLPHIN NAME             Zeiten harter Bildwechsel: gleicher Abstand = gleiches Tempo
  bildvergleich.py paare UNSER DOLPHIN NAME ANZAHL ZIEL    aehnlichste Bilder nebeneinander, Farbmittel und Abweichung (0 bis 255)

Dolphin laesst oben 9 und unten 8 Zeilen schwarz, das wird abgeschnitten. Unsere FPS-Anzeige oben rechts zaehlt nicht mit.
Steht das Bild fast still, passt vieles gleich gut: Tempo dann nur aus den Schnitten lesen, nicht aus den Paaren.
"""
import glob, os, sys, time


def load(folder, name, dolphin):
    import numpy as np
    from PIL import Image
    result = []
    for path in sorted(glob.glob(f"{folder}/{name}/*.png")):
        image = Image.open(path).convert("RGB")
        w, h = image.size
        if dolphin: image = image.crop((0, h * 9 // 480, w, h * 472 // 480))
        image = image.resize((854, 480), Image.BILINEAR)
        small = np.asarray(image.resize((160, 90), Image.BILINEAR), float).copy()
        small[:12, 130:] = 0
        result.append((float(os.path.basename(path)[:-4]), image, small))
    return result


def record(folder, name, seconds):
    sys.path.insert(0, os.path.dirname(__file__))
    import live
    run = live.Live(folder)
    os.makedirs(f"{folder}/{name}", exist_ok=True)
    start = time.time()
    while (now := time.time() - start) < float(seconds):
        run.do(f"FOTO={name}/{now:07.3f}")
        time.sleep(max(0, 0.4 - (time.time() - start - now)))


def cuts(ours, dolphin, name):
    import numpy as np
    for folder, is_dolphin in ((ours, False), (dolphin, True)):
        images = load(folder, name, is_dolphin)
        steps = [(b[0], np.abs(b[2] - a[2]).mean()) for a, b in zip(images, images[1:])]
        print(folder, " ".join(f"{t:.1f}({d:.0f})" for t, d in steps if d > 9))


def pairs(ours, dolphin, name, count, target):
    import numpy as np
    from PIL import Image
    count, theirs, found = int(count), load(dolphin, name, True), []
    for t, image, small in load(ours, name, False):
        if small.std() < 25: continue
        distance = [np.abs(small - other[2]).mean() for other in theirs]
        best = int(np.argmin(distance))
        found.append((t, theirs[best][0], distance[best], image, theirs[best][1], small.mean((0, 1)), theirs[best][2].mean((0, 1))))
    print("Bilder mit Inhalt", len(found), "Abweichung Median %.1f, groesste %.1f" % (np.median([f[2] for f in found]), max(f[2] for f in found)))
    sheet = Image.new("RGB", (1280, 360 * count))
    for row in range(count):
        part = found[len(found) * row // count:len(found) * (row + 1) // count]
        if not part: continue
        f = min(part, key=lambda f: f[2])
        print("%.1f s / %.1f s  Abweichung %.1f  unser" % f[:3], f[5].round(1), "Dolphin", f[6].round(1))
        sheet.paste(f[3].resize((640, 360)), (0, 360 * row))
        sheet.paste(f[4].resize((640, 360)), (640, 360 * row))
    sheet.save(target)


if __name__ == "__main__":
    jobs = {"aufnehmen": (record, 3), "schnitte": (cuts, 3), "paare": (pairs, 5)}
    if len(sys.argv) < 2 or sys.argv[1] not in jobs or len(sys.argv) != 2 + jobs[sys.argv[1]][1]: sys.exit(__doc__)
    jobs[sys.argv[1]][0](*sys.argv[2:])
