"""Tests fuer tools/nkit.py mit einem kleinen, selbst gebauten NKit-Image. Kein Spielinhalt."""
import io, struct, sys, tempfile, unittest, zlib
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import nkit

PART, DATA = 0x50000, 0x70000
FILES = {"a.bin": b"hallo", "dir/b.bin": bytes(range(256)) * 200, "dir/leer": b"", "z.bin": b"ende"}


def dol():
    head = bytearray(0x100)
    struct.pack_into(">I", head, 0, 0x100); struct.pack_into(">I", head, 0x90, 0x20)
    return bytes(head) + b"\x4e\x80\x00\x20" * 8


def fst(offsets, names=("a.bin", "dir", "b.bin", "leer", "z.bin")):
    text, at = b"", {}
    for n in names: at[n] = len(text); text += n.encode() + b"\0"
    row = lambda kind, name, x, y: struct.pack(">III", kind << 24 | at.get(name, 0), x, y)
    size = lambda n: len(FILES[n])
    return b"".join([row(1, "", 0, 6), row(0, names[0], offsets["a.bin"] >> 2, size("a.bin")), row(1, "dir", 0, 5),
                     row(0, "b.bin", offsets["dir/b.bin"] >> 2, size("dir/b.bin")), row(0, "leer", 0, 0),
                     row(0, "z.bin", offsets["z.bin"] >> 2, size("z.bin"))]) + text


def image(**change):
    img = bytearray(0x90000)
    put = lambda at, data: img.__setitem__(slice(at, at + len(data)), data)
    head = bytearray(0x440); head[:8] = b"TEST01\0\0"; struct.pack_into(">I", head, 0x18, 0x5D1C9EA3)
    head[0x60:0x62] = b"\1\1"; head[0x200:0x208] = b"NKIT v01"
    put(0, head)
    put(0x40000, struct.pack(">II", 1, 0x40020 >> 2)); put(0x40020, struct.pack(">II", PART >> 2, 0))
    put(PART, b"T" * 0x2A4)
    put(PART + 0x2A4, struct.pack(">7I", 0x10, 0x2C0 >> 2, 0x20, 0x300 >> 2, 0x8000 >> 2, 0x20000 >> 2, 0x20000 >> 2))
    put(PART + 0x2C0, b"M" * 0x10); put(PART + 0x300, b"C" * 0x20)
    offsets = {"a.bin": 0x4000, "dir/b.bin": 0x4100, "z.bin": 0x4100 + len(FILES["dir/b.bin"])}
    table = change.get("fst") or fst(offsets, **change.get("names", {}))
    struct.pack_into(">3I", head, 0x420, 0x3000 >> 2, 0x3800 >> 2, len(table) + 3 >> 2)
    put(DATA, head); put(DATA + 0x3000, dol()); put(DATA + 0x3800, table)
    for name, at in offsets.items(): put(DATA + at, FILES[name])
    return bytes(img)


def gcz(data, block=0x4000):
    parts, pointers, hashes, pos = [], [], [], 0
    for i in range(0, len(data), block):
        raw = data[i:i + block].ljust(block, b"\0"); packed = zlib.compress(raw)
        flag = 0
        if i // block == 3: packed, flag = raw, 1 << 63          # ein ungepackter Block
        parts.append(packed); pointers.append(pos | flag); hashes.append(zlib.adler32(packed)); pos += len(packed)
    n = len(parts)
    return struct.pack("<IIQQII", 0xB10BC001, 1, pos, len(data), block, n) + struct.pack(f"<{n}Q", *pointers) \
        + struct.pack(f"<{n}I", *hashes) + b"".join(parts)


class Nkit(unittest.TestCase):
    def read(self, data):
        return nkit.Disc(nkit.open_image(io.BytesIO(data)))

    def check(self, data):
        disc = self.read(data)
        self.assertEqual(disc.game_id, "TEST01")
        self.assertEqual(disc.main_dol(), dol())
        self.assertEqual({name: b"".join(disc.partition.chunks(at, size)) for name, at, size in disc.files()}, FILES)

    def test_iso(self): self.check(image())

    def test_gcz(self): self.check(gcz(image()))

    def test_extract(self):
        with tempfile.TemporaryDirectory() as d:
            nkit.extract(self.read(gcz(image())), Path(d) / "x")
            self.assertEqual((Path(d) / "x/files/dir/b.bin").read_bytes(), FILES["dir/b.bin"])
            self.assertEqual((Path(d) / "x/sys/main.dol").read_bytes(), dol())
            self.assertNotIn(b"NKIT", (Path(d) / "x/sys/boot.bin").read_bytes())

    def fails(self, data, text):
        with self.assertRaisesRegex(nkit.DiscError, text): self.check(data)

    def test_truncated_gcz(self): self.fails(gcz(image())[:-10], "unvollständig")

    def test_truncated_iso(self): self.fails(image()[:DATA + 0x5000], "unvollständig")

    def test_damaged_block(self):
        data = bytearray(gcz(image())); data[32 + 12 * 36 + 5] ^= 1   # im ersten Block
        self.fails(bytes(data), "beschädigt")

    def test_flipped_bit_in_unpacked_block(self):
        # Block 3 ist ungepackt: Nur die Adler-Summe kann den Schaden zeigen, zlib nicht.
        data = bytearray(gcz(image())); count = 36
        data[32 + 12 * count + struct.unpack_from("<Q", data, 32 + 8 * 3)[0] % (1 << 63) + 9] ^= 1
        with self.assertRaisesRegex(nkit.DiscError, "beschädigt .Block 3"): nkit.open_image(io.BytesIO(bytes(data))).read(3 * 0x4000, 16)

    def test_wild_block_pointer(self):
        data = bytearray(gcz(image())); struct.pack_into("<Q", data, 32 + 8, (1 << 62) + 5)
        self.fails(bytes(data), "beschädigt")

    def test_huge_table(self):
        data = bytearray(image()); struct.pack_into(">I", data, DATA + 0x428, 0x3FFFFFFF)
        self.fails(bytes(data), "unsinnige Größe")

    def test_not_nkit(self): self.fails(image().replace(b"NKIT v01", b"\0" * 8), "kein NKit")

    def test_other_file(self): self.fails(b"PK\3\4" + bytes(5000), "keine Wii-Disc")

    def test_empty(self): self.fails(b"", "keine Wii-Disc")

    def test_path_escape(self):
        self.fails(image(names={"names": ("../x", "dir", "b.bin", "leer", "z.bin")}), "Dateiname")

    def test_bad_table(self):
        self.fails(image(fst=struct.pack(">III", 1 << 24, 0, 0x7FFFFFFF)), "Dateitabelle")


if __name__ == "__main__":
    unittest.main()
