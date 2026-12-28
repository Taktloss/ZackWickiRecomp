#!/usr/bin/env python3
"""Prueft den Disc-Leser der Einrichtung mit den Testdateien aus tools/formattest.py (vorher einmal laufen lassen).

Aufruf: test_disc.py <Paketordner> <work/formate> <work/disc> <Arbeitsordner>   etwa 1 min auf 4 Kernen
Alle Formate muessen am Inhalt erkannt werden, NKit bytegleich zu work/disc sein, falsche und kaputte Dateien eine Meldung geben.
"""
import filecmp, shutil, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import schluessel

LOCKED = ("ist verschlüsselt",)
OTHER = "Diese Fassung wird nicht unterstützt"           # die andere Wii-Disc wurde ganz gelesen und dann abgelehnt
# kurz.iso: der Kopf der anderen Disc ist noch lesbar, die Fassung wird vor der Vollstaendigkeit geprueft
BROKEN = ("beschädigt", "unvollständig", "nicht vollständig")
CASES = {
    "zw.nkit.iso": None, "falsch_nkit.wbfs": None, "kurz.nkit.gcz": BROKEN,
    **{f"mw.{kind}": (OTHER,) for kind in ("iso", "wbfs", "rvz", "wia", "ciso", "gcz")}, "geteilt.wbfs": (OTHER,),
    **{f"falsch_{name}": (OTHER,) for name in ("ciso.gcz", "gcz.rvz", "iso.wbfs", "rvz.iso", "wia.bin")},
    "allein.wbfs": BROKEN, "kurz.gcz": BROKEN, "kurz.iso": (OTHER,), "kurz.rvz": BROKEN, "keine_disc.iso": ("keine Wii-Disc",), "gibt_es_nicht.iso": ("Nicht gefunden",),
}


# ohne Schluesseldatei: RVZ und WIA gehen, der Rest gibt eine Meldung
NO_KEY = {**{f"mw.{kind}": LOCKED for kind in ("iso", "wbfs", "ciso", "gcz")}, "mw.rvz": (OTHER,), "mw.wia": (OTHER,), "zw.nkit.iso": None, "falsch_iso.wbfs": LOCKED}


def key_file(folder, kind):
    """Schluesseldatei des Spielers: 16 Byte, als Text oder mitten in einem Abbild wie keys.bin"""
    key = schluessel.keys()[0]
    name, data = {"roh": ("common-key.bin", key), "text": ("common-key.bin", key.hex().encode() + b"\n"), "abbild": ("keys.bin", bytes(range(256)) + b"x" * 21 + key + bytes(700)), "falsch": ("common-key.bin", bytes(16))}[kind]
    folder.mkdir(parents=True, exist_ok=True); (folder / name).write_bytes(data)


def folders(disc, work):
    """Entpackte Disc als Ordner: heil, eine Datei abgeschnitten, ein Byte veraendert, eine Datei fehlt"""
    for name in ("heil", "dolphin", "abgeschnitten", "veraendert", "fehlt"):
        folder = work / "ordner" / name
        if name == "dolphin": folder /= "DATA"
        folder.mkdir(parents=True)
        subprocess.run(["cp", "-r", "--reflink=auto", str(disc) + "/.", folder], check=True)
        victim = max((folder / "files").rglob("*.brres"), key=lambda p: p.stat().st_size)
        if name == "abgeschnitten":
            with open(victim, "r+b") as f: f.truncate(1000)
        if name == "veraendert":
            data = bytearray(victim.read_bytes()); data[5000] ^= 1; victim.write_bytes(data)
        if name == "fehlt": victim.unlink()
        yield folder.parent if name == "dolphin" else folder, {"heil": None, "dolphin": None, "abgeschnitten": ("unvollständig",), "veraendert": ("vermutlich beschädigt. Abweichende Dateien: 1 ",), "fehlt": ("Datei fehlt",)}[name]


def same(a, b):
    compare = [filecmp.dircmp(a, b)]
    while compare:
        now = compare.pop()
        if now.left_only or now.right_only or filecmp.cmpfiles(now.left, now.right, now.common_files, shallow=False)[1:] != ([], []): return False
        compare += now.subdirs.values()
    return True


def run(package, formats, disc, work, name, expected, key="roh"):
    target = work / f"{Path(name).name}_{key}"
    if target.exists(): shutil.rmtree(target)
    target.mkdir(parents=True)
    if key: key_file(target, key)
    command = [package / "werkzeug/einrichtung", "--paket", package, "--ziel", target, "--nur-disc", "--disc", formats / name]
    done = subprocess.run(command, capture_output=True, text=True)
    text = done.stdout.strip().splitlines()[-1]
    if expected is None: good = done.returncode == 0 and same(target / "work/disc", disc)
    else: good = done.returncode == 1 and text.startswith(("FEHLER|", "ABWEICHUNG|")) and any(e in text for e in expected) and not (target / "work/disc").exists()
    good = good and not list((target / "work").glob("disc.neu*"))
    shutil.rmtree(target)
    print("gut   " if good else "FALSCH", f"{name} [{key or 'ohne Schlüssel'}]: {text[:150]}", flush=True)
    return good


def main(*arguments):
    package, formats, disc, work = map(Path, arguments)
    work.mkdir(parents=True, exist_ok=True)
    if (work / "ordner").exists(): shutil.rmtree(work / "ordner")
    cases = {**(CASES if formats.exists() else {}), **{str(folder.resolve()): expected for folder, expected in folders(disc, work)}}
    jobs = [(name, expected) for name, expected in cases.items()]
    if formats.exists(): jobs += [(name, expected, None) for name, expected in NO_KEY.items()] + [("mw.gcz", (OTHER,), "text"), ("mw.ciso", (OTHER,), "abbild"), ("mw.iso", LOCKED, "falsch")]
    with ThreadPoolExecutor(4) as pool:
        results = list(pool.map(lambda case: run(package.resolve(), formats.resolve(), disc, work.resolve(), *case), jobs))
    shutil.rmtree(work / "ordner")
    print(f"{sum(results)} von {len(results)} gut")
    return not all(results)


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]) if len(sys.argv) == 5 else __doc__)
