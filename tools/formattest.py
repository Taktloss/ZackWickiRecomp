#!/usr/bin/env python3
"""Formattest aus PLAN.md 3a: Dieselbe Disc in jedem Format muss dieselben Dateien liefern, kaputte Dateien eine Meldung.

Aufruf: formattest.py <andere Wii-Disc, von nodtool lesbar> <Zack & Wiki als NKit> <Vergleichsordner dazu, von Dolphin entpackt> <Arbeitsordner>
Die Testdateien entstehen beim ersten Lauf im Arbeitsordner (etwa 25 GB, 7 Minuten) und werden wiederverwendet.
Die Formate werden mit falscher Endung gelesen, damit die Erkennung am Inhalt geprueft ist.
"""
import hashlib
import os
import subprocess
import sys
import tempfile
import time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import disc  # noqa: E402
import nkit  # noqa: E402

PART = 2_000_000_000
JOBS = 4


def tree(folder):
    """{Pfad: SHA-256} fuer sys/ und files/."""
    result = {}
    for top in ("sys", "files"):
        for path in sorted((folder / top).rglob("*")):
            if path.is_file():
                with open(path, "rb") as stream: result[str(path.relative_to(folder))] = hashlib.file_digest(stream, "sha256").hexdigest()
    return result


def copy(source, target, begin=0, size=None):
    """Kopiert ueber einen Zwischennamen, damit ein abgebrochener Lauf nichts Halbes hinterlaesst."""
    if target.exists(): return
    partial = target.with_name(target.name + ".teil")
    with open(source, "rb") as stream, open(partial, "wb") as out:
        stream.seek(begin)
        left = size if size is not None else os.fstat(stream.fileno()).st_size - begin
        while left and (data := stream.read(min(left, 1 << 22))): out.write(data); left -= len(data)
    partial.rename(target)


def prepare(other, zack, work):
    def convert(kind):
        if (target := work / f"mw.{kind}").exists(): return
        partial = work / f"teil.{kind}"
        subprocess.run([disc.NODTOOL, "convert", other, partial], check=True, capture_output=True)
        partial.rename(target)

    def plain_nkit():
        if (target := work / "zw.nkit.iso").exists(): return
        partial = work / "zw.teil"
        with open(zack, "rb") as stream, open(partial, "wb") as out:
            image = nkit.open_image(stream)
            for at in range(0, image.size, 1 << 22): out.write(image.read(at, min(1 << 22, image.size - at)))
        partial.rename(target)
    with ThreadPoolExecutor(JOBS) as pool:
        for job in [pool.submit(convert, k) for k in ("iso", "wbfs", "ciso", "gcz", "rvz", "wia")] + [pool.submit(plain_nkit)]: job.result()
    copy(work / "mw.wbfs", work / "geteilt.wbfs", 0, PART); copy(work / "mw.wbfs", work / "geteilt.wbf1", PART)
    copy(work / "mw.wbfs", work / "allein.wbfs", 0, PART)
    for kind in ("iso", "rvz", "gcz"): copy(work / f"mw.{kind}", work / f"kurz.{kind}", 0, (work / f"mw.{kind}").stat().st_size * 2 // 3)
    copy(zack, work / "kurz.nkit.gcz", 0, zack.stat().st_size * 2 // 3)
    (work / "keine_disc.iso").write_bytes(b"PK\3\4" + bytes(100_000))
    for name, wrong in (("mw.rvz", "falsch_rvz.iso"), ("mw.gcz", "falsch_gcz.rvz"), ("mw.iso", "falsch_iso.wbfs"),
                        ("mw.wia", "falsch_wia.bin"), ("mw.ciso", "falsch_ciso.gcz"), ("zw.nkit.iso", "falsch_nkit.wbfs")):
        if not (work / wrong).exists(): os.link(work / name, work / wrong)


def main(other, zack, zack_reference, work):
    other, zack, work = Path(other).resolve(), Path(zack).resolve(), Path(work).resolve()
    zack_reference = Path(zack_reference).resolve()
    work.mkdir(parents=True, exist_ok=True)
    prepare(other, zack, work)
    began = time.time()
    # Dieselben Dateien unter falschem Namen (feste Verknuepfungen); WBFS braucht seinen Namen fuer die Teile.
    good = [("mw.wbfs", "WBFS", True), ("geteilt.wbfs", "WBFS", True), ("falsch_iso.wbfs", "ISO", True), ("falsch_ciso.gcz", "CISO", True),
            ("falsch_gcz.rvz", "GCZ", True), ("falsch_rvz.iso", "RVZ", True), ("falsch_wia.bin", "WIA", True),
            (zack, "NKit 1", False), ("falsch_nkit.wbfs", "NKit 1", False), (zack_reference, "Ordner", False)]
    bad = [("allein.wbfs", True, "unvollständig"), ("kurz.iso", True, "unvollständig"), ("kurz.rvz", True, "unvollständig"),
           ("kurz.gcz", True, "unvollständig"), ("kurz.nkit.gcz", False, "unvollständig"),
           ("keine_disc.iso", False, "keine Wii-Disc"), ("mw.wbfs", False, "nicht unterstützt"), ("gibt_es_nicht.iso", False, "Nicht gefunden")]
    with tempfile.TemporaryDirectory(dir=work) as folder:
        out = Path(folder)

        def read(index, name, any_version):
            target = out / str(index)
            result = disc.read(work / name, target, any_version)
            hashes = tree(target)
            subprocess.run(["rm", "-rf", "--", target], check=True)  # selbst angelegt
            return result, hashes

        def fails(index, name, any_version):
            target = out / f"b{index}"
            try: disc.read(work / name, target, any_version)
            except disc.DiscError as error: return str(error), target.exists()
            return "", True
        with ThreadPoolExecutor(JOBS) as pool:
            reads = [pool.submit(read, i, name, any_version) for i, (name, _, any_version) in enumerate(good)]
            failures = [pool.submit(fails, i, name, any_version) for i, (name, any_version, _) in enumerate(bad)]
            zack_hashes, other_hashes, errors = tree(zack_reference), None, 0
            for (name, kind, is_other), job in zip(good, reads):
                (found, count, damaged), hashes = job.result()
                if is_other: other_hashes = other_hashes or hashes
                same = hashes == (other_hashes if is_other else zack_hashes)
                ok = same and found == kind and count > 1000 and not damaged
                errors += not ok
                print(f"{'gut   ' if ok else 'FEHLER'} {Path(name).name:55} {found:7} {count} Dateien, Hashes {'gleich' if same else 'VERSCHIEDEN'}")
            for (name, _, text), job in zip(bad, failures):
                message, left = job.result()
                ok = text in message and not left
                errors += not ok
                print(f"{'gut   ' if ok else 'FEHLER'} {name:20} abgelehnt: {message.splitlines()[0] if message else 'NEIN'}")
    print(f"{len(good)} Lesewege, {len(bad)} Fehlerfaelle, {errors} Fehler, {time.time() - began:.0f} s")
    print("NFS: ungetestet, keine echte Datei vorhanden")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]) if len(sys.argv) == 5 else __doc__)
