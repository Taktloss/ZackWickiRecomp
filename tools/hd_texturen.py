#!/usr/bin/env python3
"""Baut aus den Texturen der eigenen Disc ein HD-Paket: 4-fach mit Real-ESRGAN, gepackt als BC7.

hd_texturen.py [--ziel ORDNER] [--faktor 2|4] [--art modell,effekt,…] [--namen DATEI] [--neu]
Liest beim ersten Mal die Texturen mit tools/disc_textures.py aus work/disc. Braucht python3 mit numpy, Pillow und xxhash, g++ und upscayl-bin mit dem Modell realesrgan-x4plus-anime. Gesucht wird im PATH und in der
Flatpak-Anwendung "Upscaler" (io.gitlab.theevilskeleton.Upscaler); mit UPSCAYL=/pfad/upscayl-bin geht auch eine andere Stelle.
Schon fertige Dateien bleiben, ein abgebrochener Lauf macht dort weiter. Das Ergebnis ist Spielinhalt und bleibt auf diesem Rechner.
"""
import argparse, concurrent.futures, glob, os, re, shutil, signal, subprocess, sys, time
import numpy as np
from PIL import Image

PAD, BATCH, MODEL = 8, 80, "realesrgan-x4plus-anime"
FLAT = ("oberflaeche", "schrift", "hinweis", "illustration")  # im Original ohne Verkleinerungsstufen
KINDS = ["modell", "effekt", "oberflaeche", "schrift", "hinweis", "illustration"]


def upscayl():
    found = os.environ.get("UPSCAYL") or shutil.which("upscayl-bin")
    if not found:
        try: base = subprocess.run(["flatpak", "info", "--show-location", "io.gitlab.theevilskeleton.Upscaler"], capture_output=True, text=True).stdout.strip()
        except FileNotFoundError: base = ""
        found = base + "/files/bin/upscayl-bin"
    models = os.environ.get("UPSCAYL_MODELS") or os.path.dirname(found) + "/models"
    if not os.path.exists(found) or not os.path.exists(f"{models}/{MODEL}.bin"):
        sys.exit("upscayl-bin oder das Modell fehlt. Am einfachsten: flatpak install flathub io.gitlab.theevilskeleton.Upscaler")
    return found, models


def scale_for(w, h, wanted):
    while wanted > 1 and (w * h * wanted * wanted > 2048 * 2048 or max(w, h) * wanted > 4096): wanted //= 2
    return wanted


def tiles(a, axis):  # schliesst die Textur nahtlos an sich selbst an?
    a = np.moveaxis(a.astype(np.int32), axis, 0)
    seam = np.abs(a[0] - a[-1]).mean()
    return seam <= 2 * max(np.abs(a[1] - a[0]).mean(), np.abs(a[-1] - a[-2]).mean()) + 2


def padded(a):  # Rand: Fortsetzung bei Kacheln, sonst Randpunkt wiederholt
    for axis in (0, 1):
        width = [(0, 0)] * a.ndim; width[axis] = (PAD, PAD)
        a = np.pad(a, width, "wrap" if tiles(a, axis) else "edge")
    return a


def bleed(rgb, alpha):  # Farbe in durchsichtige Punkte ziehen, sonst entstehen dunkle Saeume
    rgb, known = rgb.astype(np.float32), alpha > 0
    if known.all() or not known.any(): return rgb.astype(np.uint8)
    rgb[~known] = 0
    for _ in range(12):
        total, count = np.zeros_like(rgb), np.zeros(known.shape, np.float32)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            k = np.roll(known, (dy, dx), (0, 1)); total += np.roll(rgb, (dy, dx), (0, 1)) * k[..., None]; count += k
        new = ~known & (count > 0)
        if not new.any(): break
        rgb[new] = total[new] / count[new][:, None]; known = known | new
    rgb[~known] = rgb[alpha > 0].mean(0)
    return rgb.astype(np.uint8)


def prepare(args):
    path, folder = args
    a = np.asarray(Image.open(path).convert("RGBA"))
    name, form = os.path.basename(path)[:-4], int(path.rsplit("_", 1)[1][:-4])
    h, w = a.shape[:2]
    if min(w, h) < 16 or np.ptp(a.reshape(-1, 4), axis=0).max() < 8: return None  # Farbtabellen und einfarbige Flaechen
    parts = {}
    if form in (0, 1): parts["i"] = a[..., :1].repeat(3, 2)  # Farbe und Deckung sind derselbe Wert
    else:
        parts["c"] = bleed(a[..., :3], a[..., 3]) if form in (5, 9, 8, 10) else a[..., :3]
        if np.ptp(a[..., 3]): parts["a"] = a[..., 3:].repeat(3, 2)
        elif a[0, 0, 3] < 255: open(f"{folder}/../{name}.deckung", "w").write(str(a[0, 0, 3]))  # ueberall gleich halb durchsichtig
    for key, image in parts.items(): Image.fromarray(padded(image)).save(f"{folder}/{name}.{key}.png", compress_level=1)
    return name


def restored(folder, name, key, w, h, factor):
    big = Image.open(f"{folder}/aus/{name}.{key}.png").convert("RGB")
    small = Image.open(f"{folder}/ein/{name}.{key}.png")
    # Das Modell verschiebt Farben und verschluckt schwache Toene: Unterschied zum Original weich zurueckrechnen
    delta = np.asarray(small, np.float32) - np.asarray(big.reduce(4), np.float32)
    up = np.stack([np.asarray(Image.fromarray(delta[..., k]).resize(big.size, Image.BICUBIC)) for k in range(3)], -1)
    out = np.clip(np.asarray(big, np.float32) + up, 0, 255)[PAD * 4:PAD * 4 + h * 4, PAD * 4:PAD * 4 + w * 4]
    if factor < 4: out = out.reshape(h * factor, 4 // factor, w * factor, 4 // factor, 3).mean((1, 3))
    return out


def finish(args):
    folder, name, target, wanted, flat = args
    w, h = map(int, re.match(r"tex1_(\d+)x(\d+)", name).groups())
    factor = scale_for(w, h, wanted)
    if factor < 2: return None
    out = np.full((h * factor, w * factor, 4), 255, np.uint8)
    if os.path.exists(f"{folder}/aus/{name}.i.png"): out[:] = restored(folder, name, "i", w, h, factor).mean(-1, keepdims=True).round()
    else:
        out[..., :3] = restored(folder, name, "c", w, h, factor).round()
        if os.path.exists(f"{folder}/ein/{name}.a.png"): out[..., 3] = restored(folder, name, "a", w, h, factor).mean(-1).round()
        elif os.path.exists(f"{folder}/{name}.deckung"): out[..., 3] = int(open(f"{folder}/{name}.deckung").read())
    out.tofile(f"{folder}/roh/{name}.rgba")
    # 2D-Bilder: Stufen nur bis zur Originalgroesse, sonst wird kleine Schrift bei 1x blass
    levels = factor.bit_length() if flat else 0
    return f"{folder}/roh/{name}.rgba\t{w * factor}\t{h * factor}\t{levels}\t{target}/{name}.dds\n"


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    p.add_argument("--quelle", default="work/texturen"); p.add_argument("--ziel", default="work/mods/HD-Texturen/textures")
    p.add_argument("--faktor", type=int, choices=(2, 4), default=4); p.add_argument("--art", default=",".join(KINDS))
    p.add_argument("--namen", help="Datei mit Texturnamen, nur diese"); p.add_argument("--neu", action="store_true")
    o = p.parse_args()
    program, models = upscayl()
    os.sched_setaffinity(0, set(sorted(os.sched_getaffinity(0))[:4]))
    if not os.path.exists(o.quelle + "/liste.txt"):
        print("Texturen der Disc auslesen …", flush=True)
        subprocess.run([sys.executable, "-W", "ignore", "tools/disc_textures.py", o.quelle], check=True)
    packer = "work/bc7"
    if not os.path.exists(packer) or os.path.getmtime(packer) < os.path.getmtime("tools/hd/bc7.cpp"):
        subprocess.run(["g++", "-O3", "-march=x86-64-v3", "-std=c++20", "-pthread", "tools/hd/bc7.cpp", "-o", packer], check=True)
    os.makedirs(o.ziel, exist_ok=True)
    only = set(open(o.namen).read().split()) if o.namen else None
    paths = [x for art in o.art.split(",") for x in sorted(glob.glob(f"{o.quelle}/{art}/tex1_*.png"))]
    paths = list({os.path.basename(x)[:-4]: x for x in reversed(paths) if only is None or os.path.basename(x)[:-4] in only}.values())[::-1]
    if not o.neu: paths = [x for x in paths if not os.path.exists(f"{o.ziel}/{os.path.basename(x)[:-4]}.dds")]
    flat = {os.path.basename(x)[:-4] for x in paths if os.path.basename(os.path.dirname(x)) in FLAT}
    signal.signal(signal.SIGTERM, lambda *_: sys.exit("abgebrochen"))  # damit unten aufgeraeumt wird
    for old in glob.glob("work/hd_zwischen_*"):  # Reste eines hart beendeten Laufs
        if not os.path.exists("/proc/" + old.rsplit("_", 1)[1]): shutil.rmtree(old, ignore_errors=True)
    start, made, folder = time.time(), 0, f"work/hd_zwischen_{os.getpid()}"
    try:
        with concurrent.futures.ProcessPoolExecutor(4) as pool:
            for at in range(0, len(paths), BATCH):
                shutil.rmtree(folder, ignore_errors=True)
                for d in ("ein", "aus", "roh"): os.makedirs(f"{folder}/{d}")
                names = [n for n in pool.map(prepare, [(x, folder + "/ein") for x in paths[at:at + BATCH]]) if n]
                if names:
                    run = subprocess.run([program, "-i", folder + "/ein", "-o", folder + "/aus", "-m", models, "-n", MODEL, "-s", "4", "-f", "png"], capture_output=True, text=True)
                    if run.returncode or len(os.listdir(folder + "/aus")) != len(os.listdir(folder + "/ein")): sys.exit("upscayl-bin fehlgeschlagen:\n" + run.stderr[-2000:])
                    jobs = [j for j in pool.map(finish, [(folder, n, o.ziel, o.faktor, n in flat) for n in names]) if j]
                    open(folder + "/auftrag", "w").writelines(jobs)
                    subprocess.run([packer, folder + "/auftrag"], check=True); made += len(jobs)
                print(f"{min(at + BATCH, len(paths))} von {len(paths)}, {made} erzeugt, {time.time() - start:.0f} s", flush=True)
    finally: shutil.rmtree(folder, ignore_errors=True)


if __name__ == "__main__": main()
