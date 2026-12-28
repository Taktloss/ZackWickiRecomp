#!/usr/bin/env python3
"""Beweist, dass ein Paket nichts aus dem Spiel enthaelt. Aufruf: pruefen.py <Paketordner> <work/disc> <work/rtzp08/generated>

1. Keine Datei ist eine Datei der Disc (SHA-1 aller Dateien aus projects/rtzp08/dateien.sha1, dazu main.dol und die uebrigen Systemdateien).
2. Kein Stueck von 32 Byte aus main.dol (Code und Daten, jede Lage) kommt vor. Ausgenommen sind eintoenige Stuecke
   (weniger als 12 verschiedene Bytes), gleichmaessige Zahlenreihen und allgemeine Tabellen und Texte aus dem Datenteil,
   die auch ohne das Spiel in freier Software stehen: jeder solche Inhalt steht mit Herkunft in erlaubt().
   Fuer den Codeteil von main.dol gibt es keine Ausnahme.
3. Kein uebersetzter Code: weder Quelltext noch Funktionsnamen func_8....... in Programmen und Bibliotheken, noch Dateien aus generated/.
4. Kein Format der Disc (Regeln aus tools/check_repo.py) und kein privater Schluessel im PEM-Format.
   Kein Wii-Schluessel, weder als Bytes noch als Hexzahlen (schluessel.py nimmt sie aus nodtool).
5. Kein Pfad aus dem persoenlichen Ordner dieses Rechners, also kein Benutzername.
"""
import hashlib, multiprocessing, re, struct, sys
from pathlib import Path
sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
sys.path.insert(0, str(Path(__file__).resolve().parent))
import check_repo, schluessel

WINDOW = 32
CODE = 2        # die ersten Abschnitte von main.dol (.init, .text) sind Maschinencode
TRANSLATED = re.compile(rb"MKW_TRANSLATED_ENTRY\(func_8[0-9A-F]{7}\)|(?<![0-9A-Za-z_])func_8[0-9A-Fa-f]{7}(?![0-9A-Fa-f])")
HID = re.compile(rb"(\x85.\x95.\x09\x01[\x81\x91]\x00)+", re.S)


def erlaubt():
    """Inhalte, die auch im Datenteil von main.dol stehen, aber nicht daher stammen."""
    table = Path("engine/wiicompiled/runtime/src/wiimote/wiimote_ext_crypto.cpp").read_text()
    return (
        # Verschluesselung der Wiimote-Erweiterungen, aus Dolphin (GPL)
        bytes(int(v, 16) for v in re.findall(r"0x([0-9a-f]{2})\b", table)),
        # Pfad der Systemeinstellungen auf jeder Wii
        b"/title/00000001/00000002/data/setting.txt",
        # Funktionsname aus dem Bluetooth-Treiber, steht in unserer Zuordnung sdk_map.txt
        b"btm_sec_pin_code_request_timeout",
        # Meldungen der zlib
        b"invalid literal/length code\0invalid distance code\0",
        b"invalid distance too far back\0invalid distance code\0invalid literal/length code\0",
        b"incorrect header check\0unknown compression method\0invalid window size\0unknown header flags set\0"
        b"header crc mismatch\0invalid block type\0invalid stored block lengths\0too many length or distance symbols\0"
        b"invalid code lengths set\0invalid bit length repeat\0invalid literal/lengths set\0invalid distances set\0"
        b"invalid code -- missing end-of-block\0incorrect data check\0incorrect length check\0",
        b"invalid bit length repeat" + bytes(7),
        # Reihenfolge der Bildpunkte in Wii-Texturen (Aurora)
        bytes.fromhex("80818283a0a1a2a384858687a4a5a6a788898a8ba8a9aaab8c8d8e8facadaeaf"),
        # Zahlenpaare in System.Linq.Parallel.dll
        b"".join(struct.pack(">HH", v, v + 3) for v in range(0x89, 0xB0, 2)),
    )


def sections(dol):
    head = struct.unpack(">54I", dol[:0xD8])
    assert sum(map(bool, head[36:43])) == CODE, "unerwartete Abschnitte"
    return [dol[head[i]:head[i] + head[36 + i]] for i in range(18) if head[36 + i]]


def regular(piece):
    """Gleichmaessige Zahlenreihe aus Bytes, 16 oder 32 Bit, hoechstens zwei Spruenge (ctype-Tabellen, Alphabete)"""
    for form in ("32B", ">16H", "<16H", ">8I", "<8I"):
        values = struct.unpack(form, piece)
        steps = [b - a for a, b in zip(values, values[1:])]
        common = max(set(steps), key=steps.count)
        if abs(common) <= 0x10 and len(steps) - steps.count(common) <= (2 if len(steps) > 7 else 0): return True
    return False


def windows(dol):
    """Alle 32-Byte-Stuecke an 32-Byte-Grenzen. Gesucht wird in jeder Lage: Ein Fund ab 63 Byte Laenge entgeht nicht."""
    found = {}
    for index, part in enumerate(sections(dol)):
        for at in range(0, len(part) - WINDOW + 1, WINDOW):
            piece = part[at:at + WINDOW]
            if len(set(piece)) >= 12 and not regular(piece): found[piece] = found.get(piece, False) or index < CODE
    return found


def scan(data, pieces):
    """Treffer in jeder Lage. Vorauswahl ueber die ersten 8 Byte, mit numpy."""
    import numpy
    if len(data) < WINDOW: return []
    keys = scan.keys.setdefault(id(pieces), numpy.array(sorted({struct.unpack("<Q", p[:8])[0] for p in pieces}), dtype="<u8"))
    hits = []
    for shift in range(8):
        view = numpy.frombuffer(data, dtype="<u8", offset=shift, count=(len(data) - shift) // 8)
        index = numpy.searchsorted(keys, view); index[index == len(keys)] = 0
        for word in numpy.nonzero(keys[index] == view)[0]:
            at = int(word) * 8 + shift
            if data[at:at + WINDOW] in pieces: hits.append(at)
    return hits
scan.keys = {}


def inspect(path, name):
    """Funde in einer Datei. Laeuft in mehreren Prozessen, die Vorgaben stehen in inspect.*"""
    data, problems = path.read_bytes(), []
    digest = hashlib.sha1(data).hexdigest()
    if data and digest in inspect.known: problems.append("Datei von der Disc")
    if data and digest in inspect.made: problems.append("vom Übersetzer erzeugt")
    if re.search(rb"-----BEGIN [A-Z ]*PRIVATE KEY-----\s*\n[A-Za-z0-9+/=\s]{100,}", data): problems.append("privater Schlüssel")
    if re.search(r"\.(wbfs|iso|rvz|wia|gcz|ciso|dol|rso|rel|brres|brsar|arc|thp|ssd)$|(^|/)func_8", name, re.I): problems.append("verbotener Name")
    if schluessel.contains(data): problems.append("Wii-Schlüssel")
    for offset, magic in check_repo.MAGIC:
        if data[offset:offset + len(magic)] == magic: problems.append(f"Spielformat {magic!r}")
    found = {m.group().decode() for m in TRANSLATED.finditer(data)}
    if found: problems.append(f"{len(found)} Namen übersetzter Funktionen, z. B. {', '.join(sorted(found)[:4])}")
    for home in (str(Path.home()), Path.home().name):
        if len(home) > 3 and any(home.encode(form) in data for form in ("utf-8", "utf-16le")): problems.append(f"privater Pfad oder Name {home}"); break
    code, other = [], []
    for at in scan(data, inspect.pieces):
        piece = data[at:at + WINDOW]
        if inspect.pieces[piece]: code.append(at)
        elif not HID.fullmatch(piece) and not any(piece in known for known in inspect.free): other.append(at)
    if code: problems.append(f"{len(code)} Stücke Maschinencode aus main.dol, erstes ab {code[0]:#x}")
    if other: problems.append(f"{len(other)} Stücke Daten aus main.dol, erstes ab {other[0]:#x}: {data[other[0]:other[0] + WINDOW].hex()}")
    return [f"{name}: {text}" for text in problems], len(data)


def check(package, disc, generated):
    inspect.pieces = windows((disc / "sys/main.dol").read_bytes())
    inspect.known = {digest for digest, _ in check_repo.checksums(Path("projects/rtzp08/dateien.sha1"))}
    inspect.known |= {hashlib.sha1(p.read_bytes()).hexdigest() for p in [*disc.glob("*.bin"), *(disc / "sys").iterdir()]}
    inspect.made = {hashlib.sha1(p.read_bytes()).hexdigest() for p in generated.rglob("*") if p.is_file() and "functions" not in p.parts}
    inspect.free = erlaubt()
    if not inspect.made: raise SystemExit(f"{generated} ist leer, so sagt die Prüfung nichts aus")
    paths = sorted((p for p in package.rglob("*") if p.is_file() and not p.is_symlink()), key=lambda p: -p.stat().st_size)
    with multiprocessing.get_context("fork").Pool(4) as pool:
        results = pool.starmap(inspect, [(p, str(p.relative_to(package))) for p in paths], chunksize=1)
    return sorted(text for texts, _ in results for text in texts), (f"{len(paths)} Dateien, {sum(size for _, size in results) / 1e6:.0f} MB "
        f"gegen {len(inspect.pieces)} Stücke aus main.dol und {len(inspect.known) + len(inspect.made)} Prüfsummen")


def main(package, disc, generated):
    problems, text = check(Path(package), Path(disc), Path(generated))
    print(*problems, sep="\n")
    print(text + (f": {len(problems)} Funde" if problems else ": kein Spielcode, keine Spieldaten"))
    return bool(problems)


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]) if len(sys.argv) == 4 else __doc__)
