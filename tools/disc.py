#!/usr/bin/env python3
"""Entpackt eine eigene Wii-Disc in jedem gaengigen Format und prueft die Fassung.

Aufruf: disc.py <Datei oder entpackter Ordner> <Zielordner> [--jede-fassung]
Das Format wird am Inhalt erkannt, nicht an der Endung. NKit 1 liest nkit.py, alles andere nodtool (ref/nod,
gebaut mit "cargo build --release -p nodtool"; anderer Ort ueber die Umgebungsvariable NODTOOL).
Ergebnis ist immer gleich: sys/ und files/. Der Zielordner erscheint erst, wenn alles gelesen und geprueft ist.
"""
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import nkit  # noqa: E402
from nkit import DiscError  # noqa: E402

GAME_ID, GAME_REVISION = "RTZP08", 0
MAIN_DOL = "e6c041e393054df84bf3f5a737560ba22393847e4ed8178c7deea5d7dae72295"
NODTOOL = Path(os.environ.get("NODTOOL") or Path(__file__).resolve().parent.parent / "ref/nod/target/release/nodtool")
CHECKSUMS = Path(__file__).resolve().parent.parent / "projects/rtzp08/dateien.sha1"
WII = b"\x5d\x1c\x9e\xa3"
MAGIC = {b"WBFS": "WBFS", b"RVZ\1": "RVZ", b"WIA\1": "WIA", b"CISO": "CISO", b"EGGS": "NFS"}


def detect(path):
    """Name des Formats, am Inhalt erkannt."""
    if path.is_dir():
        if (path / "sys/main.dol").is_file() and (path / "files").is_dir(): return "Ordner"
        raise DiscError("Der Ordner ist keine entpackte Disc: sys/main.dol oder files/ fehlt.")
    with open(path, "rb") as stream:
        head = stream.read(0x440)
        if head[:4] in MAGIC: return MAGIC[head[:4]]
        packed = head[:4] == struct.pack("<I", nkit.GczImage.MAGIC)
        if packed:
            try: head = nkit.open_image(stream).read(0, 0x440)
            except (struct.error, OverflowError, MemoryError): raise DiscError("Der GCZ-Kopf ist beschädigt.") from None
    if head[0x18:0x1C] == WII:
        if head[0x200:0x208] == b"NKIT v01": return "NKit 1"
        return "GCZ" if packed else "ISO"
    raise DiscError("Das ist keine Wii-Disc in einem bekannten Format (ISO, WBFS, RVZ, WIA, CISO, GCZ, NFS, NKit).")


def nod(path, target):
    if not NODTOOL.is_file(): raise DiscError(f"nodtool fehlt: {NODTOOL}")
    # Ohne --validate: Das prueft auch unbenutzte Bloecke und lehnt dadurch gesunde, verkleinerte WBFS-Dateien ab.
    # Stille Schaeden findet damaged_files().
    run = subprocess.run([NODTOOL, "extract", "-q", path, target], capture_output=True, text=True, errors="replace")
    if run.returncode or not (target / "sys/main.dol").is_file():
        lines = [line for line in (run.stderr + run.stdout).splitlines() if line.strip()]
        raise DiscError("Die Disc lässt sich nicht vollständig lesen, sie ist beschädigt oder unvollständig. "
                        "Bei geteilten Dateien müssen alle Teile (.wbf1, …) daneben liegen.\n  nodtool: " + " | ".join(lines[-3:]))


def check_files(folder):
    """Jede Datei der Dateitabelle muss mit ihrer Groesse da sein. Liefert ihre Anzahl."""
    table, count = (folder / "sys/fst.bin").read_bytes(), 0
    for name, _, size in nkit.table_files(table):
        path = folder / "files" / name
        if not path.is_file() or path.stat().st_size != size: raise DiscError(f"Datei fehlt oder ist unvollständig: {name}")
        count += 1
    return count


def read_nkit(stream, target):
    try:
        nkit.extract(nkit.Disc(nkit.open_image(stream)), target)
    except (struct.error, IndexError, ValueError, OverflowError, MemoryError) as error:
        raise DiscError(f"Die NKit-Datei ist beschädigt ({type(error).__name__}).") from error


def damaged_files(folder):
    """Dateien, deren Inhalt von der Pruefsummenliste abweicht. Grundlage der Liste ist eine einzige Disc, darum nur ein Hinweis."""
    result = []
    for line in CHECKSUMS.read_text(encoding="utf-8").splitlines():
        expected, name = line.split("  ", 1)
        path = folder / "files" / name
        if not path.is_file(): result.append(name); continue
        with open(path, "rb") as stream:
            if hashlib.file_digest(stream, "sha1").hexdigest() != expected: result.append(name)
    return result


def check_version(folder):
    boot, dol = (folder / "sys/boot.bin").read_bytes(), (folder / "sys/main.dol").read_bytes()
    if len(boot) < 0x440: raise DiscError("Der Disc-Kopf (sys/boot.bin) ist beschädigt.")
    if hashlib.sha256(dol).hexdigest() != MAIN_DOL:
        found = f"{boot[:6].decode('ascii', 'replace')} Revision {boot[7]}"
        reason = "Die main.dol ist verändert." if found == f"{GAME_ID} Revision {GAME_REVISION}" else f"Gefunden: {found}."
        raise DiscError(f"Diese Fassung wird nicht unterstützt, nur Zack & Wiki für Europa ({GAME_ID} Revision {GAME_REVISION}). {reason}")


def read(source, target, any_version=False):
    """Entpackt source nach target und liefert (Format, Anzahl Dateien, abweichende Dateien)."""
    source, target = Path(source), Path(target)
    if not source.exists(): raise DiscError(f"Nicht gefunden: {source}")
    if target.exists(): raise DiscError(f"Den Zielordner gibt es schon: {target}")
    if source.is_dir() and target.resolve().is_relative_to(source.resolve()):
        raise DiscError("Der Zielordner darf nicht im Quellordner liegen.")
    kind = detect(source)
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix=target.name + ".", dir=target.parent) as folder:
        work = Path(folder) / "disc"
        if kind == "Ordner":
            shutil.copytree(source, work)
        elif kind == "NKit 1":
            with open(source, "rb") as stream: read_nkit(stream, work)
        else:
            nod(source, work)
        if not any_version: check_version(work)
        count = check_files(work)
        damaged = [] if any_version else damaged_files(work)
        work.rename(target)
    return kind, count, damaged


def main(arguments):
    options = [a for a in arguments if a.startswith("--")]
    paths = [a for a in arguments if not a.startswith("--")]
    if len(paths) != 2 or set(options) - {"--jede-fassung"}: return __doc__
    try:
        kind, count, damaged = read(*paths, any_version=bool(options))
    except (DiscError, OSError) as error:
        return f"Fehler: {error}"
    print(f"{kind}: {count} Dateien nach {paths[1]} entpackt")
    if options: print("HINWEIS: fremde Fassung, der Inhalt der Dateien wurde nicht mit Prüfsummen verglichen.")
    if damaged:
        print(f"WARNUNG: {len(damaged)} Dateien weichen von der bekannten Disc ab, vermutlich ist das Image beschädigt: "
              + ", ".join(damaged[:5]) + (" …" if len(damaged) > 5 else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
