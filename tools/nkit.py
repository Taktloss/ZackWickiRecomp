#!/usr/bin/env python3
"""Liest Wii-Discs im Format NKit 1 (.nkit.iso, .nkit.gcz) und entpackt die Spielpartition.

Aufruf: nkit.py <Image> [<Zielordner>]     ohne Ziel: nur anzeigen
NKit 1 legt die Partitionen unverschluesselt und ohne Pruefbloecke ab und entfernt Fuelldaten. Die Dateitabelle
nennt schon die neuen Plaetze. Das Format wird am Inhalt erkannt, nicht an der Endung.
Ausgabe wie bei Dolphin: sys/ (boot.bin, bi2.bin, apploader.img, main.dol, fst.bin) und files/.
"""
import hashlib
import struct
import sys
import zlib
from pathlib import Path

CHUNK = 1 << 20
MAX_DISC = 9 << 30          # zweilagige Wii-Disc: 8,5 GB
MAX_SYSTEM = 64 << 20      # main.dol, Dateitabelle und Apploader sind viel kleiner


class DiscError(Exception):
    """Fehler mit einer Meldung, die der Nutzer lesen soll."""


class PlainImage:
    def __init__(self, stream):
        self.stream = stream
        self.size = stream.seek(0, 2)

    def read(self, at, size):
        self.stream.seek(at)
        data = self.stream.read(size)
        if len(data) != size:
            raise DiscError(f"Das Image ist unvollständig: Ab {at:#x} fehlen {size - len(data)} Byte.")
        return data


class GczImage:
    """GCZ: Kopf, Zeiger (Bit 63 = ungepackt), Adler-32 je Block, dann die Bloecke. Little-endian."""
    MAGIC = 0xB10BC001

    def __init__(self, stream):
        self.raw = PlainImage(stream)
        _, _, packed, self.size, self.block, count = struct.unpack("<IIQQII", self.raw.read(0, 32))
        self.start = 32 + 12 * count
        if not self.block or count != -(-self.size // self.block):
            raise DiscError("Der GCZ-Kopf ist beschädigt.")
        if self.raw.size < self.start + packed or self.size > MAX_DISC:
            raise DiscError(f"Die GCZ-Datei ist unvollständig: {self.start + packed - self.raw.size} Byte fehlen.")
        self.pointers = struct.unpack(f"<{count}Q", self.raw.read(32, 8 * count)) + (packed,)
        self.hashes = struct.unpack(f"<{count}I", self.raw.read(32 + 8 * count, 4 * count))
        self.cached = (-1, b"")

    def _block(self, index):
        if self.cached[0] != index:
            at, end = (p & ~(1 << 63) for p in self.pointers[index:index + 2])
            damaged = DiscError(f"Die GCZ-Datei ist beschädigt (Block {index}).")
            if end < at or end - at > 2 * self.block: raise damaged
            data = self.raw.read(self.start + at, end - at)
            if zlib.adler32(data) != self.hashes[index]: raise damaged
            if not self.pointers[index] >> 63:
                try: data = zlib.decompress(data)
                except zlib.error: raise damaged from None
            if len(data) != self.block: raise damaged
            self.cached = index, data
        return self.cached[1]

    def read(self, at, size):
        if at + size > self.size:
            raise DiscError(f"Das Image ist unvollständig: Ab {at:#x} fehlen {at + size - self.size} Byte.")
        parts = []
        while size:
            part = self._block(at // self.block)[at % self.block:][:size]
            parts.append(part); at += len(part); size -= len(part)
        return b"".join(parts)


def small(size):
    """Groesse aus einem Kopf, die unsinnig gross waere, bedeutet einen Schaden."""
    if size > MAX_SYSTEM: raise DiscError("Die Disc ist beschädigt: unsinnige Größe im Kopf.")
    return size


class Partition:
    def __init__(self, image, start):
        self.image, self.start = image, start
        size, self.tmd_at, cert, cert_at, _, data_at, _ = struct.unpack(">7I", image.read(start + 0x2A4, 28))
        self.tmd = image.read(start + self.tmd_at * 4, small(size))
        self.cert = image.read(start + cert_at * 4, small(cert))
        self.ticket = image.read(start, 0x2A4)
        self.data = start + data_at * 4

    def read(self, at, size):
        return self.image.read(self.data + at, size)

    def chunks(self, at, size):
        for begin in range(at, at + size, CHUNK):
            yield self.read(begin, min(CHUNK, at + size - begin))


def open_image(stream):
    image = PlainImage(stream)
    if image.size >= 32 and struct.unpack("<I", image.read(0, 4))[0] == GczImage.MAGIC:
        return GczImage(stream)
    return image


def table_files(table):
    """[(Pfad, Platz in der Partition, Größe)] in der Reihenfolge der Dateitabelle."""
    damaged = DiscError("Die Dateitabelle ist beschädigt.")
    count = struct.unpack_from(">I", table, 8)[0] if len(table) >= 12 else 0
    if not 0 < count * 12 <= len(table): raise damaged
    found, folders = [], [(count, "")]
    for index in range(1, count):
        while index >= folders[-1][0]: folders.pop()
        word, at, size = struct.unpack_from(">3I", table, 12 * index)
        begin = 12 * count + (word & 0xFFFFFF)
        end = table.find(b"\0", begin)
        if end < 0: raise damaged
        name = table[begin:end].decode("shift_jis", "replace")
        if name in ("", ".", "..") or "/" in name or "\\" in name:
            raise DiscError(f"Unzulässiger Dateiname in der Dateitabelle: {name!r}")
        if word >> 24:
            if not index < size <= folders[-1][0]: raise damaged
            folders.append((size, folders[-1][1] + name + "/"))
        else:
            found.append((folders[-1][1] + name, at * 4, size))
    return found


class Disc:
    """Spielpartition eines NKit-1-Images."""

    def __init__(self, image):
        if image.size < 0x440 or image.read(0x18, 4) != b"\x5d\x1c\x9e\xa3":
            raise DiscError("Das ist keine Wii-Disc.")
        self.header = image.read(0, 0x440)
        if self.header[0x200:0x208] != b"NKIT v01":
            raise DiscError("Das ist kein NKit-1-Image.")
        self.partition = Partition(image, self._game_partition(image))
        self.boot = self.partition.read(0, 0x440)
        if self.boot[0x18:0x1C] != b"\x5d\x1c\x9e\xa3":
            raise DiscError("Der Kopf der Spielpartition ist beschädigt.")
        self.game_id = self.boot[:6].decode("ascii", "replace")
        self.dol_at, self.fst_at, self.fst_size = (4 * v for v in struct.unpack_from(">3I", self.boot, 0x420))

    @staticmethod
    def _game_partition(image):
        for group in range(4):
            count, table = struct.unpack(">II", image.read(0x40000 + 8 * group, 8))
            for index in range(min(count, 64)):
                at, kind = struct.unpack(">II", image.read(table * 4 + 8 * index, 8))
                if kind == 0: return at * 4
        raise DiscError("Die Disc enthält keine Spielpartition.")

    def main_dol(self):
        head = self.partition.read(self.dol_at, 0x100)
        return self.partition.read(self.dol_at, small(max(struct.unpack_from(">I", head, 4 * i)[0] +
                                                    struct.unpack_from(">I", head, 0x90 + 4 * i)[0] for i in range(18))))

    def apploader(self):
        size, trailer = struct.unpack(">II", self.partition.read(0x2454, 8))
        return self.partition.read(0x2440, small(0x20 + size + trailer))

    def fst(self):
        return self.partition.read(self.fst_at, small(self.fst_size))

    def files(self):
        return table_files(self.fst())


def extract(disc, target):
    # Die NKit-Kennung im Kopf stammt vom Umwandeln, auf der Disc stehen dort Nullen (Dolphin macht es genauso).
    boot = disc.boot[:0x200] + bytes(0x1C) + disc.boot[0x21C:]
    system = {"sys/boot.bin": boot, "sys/bi2.bin": disc.partition.read(0x440, 0x2000),
              "sys/apploader.img": disc.apploader(), "sys/main.dol": disc.main_dol(), "sys/fst.bin": disc.fst(),
              "ticket.bin": disc.partition.ticket, "tmd.bin": disc.partition.tmd, "cert.bin": disc.partition.cert}
    for name, data in system.items():
        (target / name).parent.mkdir(parents=True, exist_ok=True)
        (target / name).write_bytes(data)
    (target / "files").mkdir(exist_ok=True)
    for name, at, size in disc.files():
        path = target / "files" / name
        path.parent.mkdir(parents=True, exist_ok=True)
        with open(path, "wb") as out:
            out.writelines(disc.partition.chunks(at, size))


def main(source, target=None):
    try:
        with open(source, "rb") as stream:
            disc = Disc(open_image(stream))
            dol, files = disc.main_dol(), disc.files()
            print(f"{disc.game_id}, Revision {disc.boot[7]} (Spielpartition), {disc.header[7]} (Disc-Kopf)")
            print(f"main.dol {len(dol)} Byte, SHA-256 {hashlib.sha256(dol).hexdigest()}")
            print(f"{len(files)} Dateien, {sum(f[2] for f in files)} Byte")
            if target:
                extract(disc, Path(target))
                print("entpackt nach", target)
    except (DiscError, OSError) as error:
        return f"Fehler: {error}"
    return 0


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]) if len(sys.argv) in (2, 3) else __doc__)
