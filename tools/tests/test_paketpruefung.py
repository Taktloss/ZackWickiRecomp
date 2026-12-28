"""Gegentest fuer tools/paket/pruefen.py: absichtlich eingeschmuggelte Spieldaten muessen auffallen. Mit erfundenen Daten."""
import os, random, struct, sys, tempfile, unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent.parent
sys.path[:0] = [str(ROOT / "tools/paket")]
import pruefen


class Pruefung(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory(); self.addCleanup(folder.cleanup)
        before = os.getcwd(); os.chdir(ROOT); self.addCleanup(os.chdir, before)
        pruefen.scan.keys.clear()
        root = Path(folder.name)
        self.package, self.disc, self.generated = (root / name for name in ("paket", "disc", "generated"))
        rand = random.Random(1)
        self.code, self.data = rand.randbytes(4096), rand.randbytes(4096)
        # Kopf einer DOL: zwei Code-Abschnitte, ein Datenabschnitt
        offsets, sizes = [0] * 18, [0] * 18
        offsets[0], sizes[0], offsets[1], sizes[1], offsets[7], sizes[7] = 0x100, 2048, 0x900, 2048, 0x1100, 4096
        head = struct.pack(">18I", *offsets) + bytes(72) + struct.pack(">18I", *sizes)
        (self.disc / "sys").mkdir(parents=True); self.generated.mkdir(); self.package.mkdir()
        (self.disc / "sys/main.dol").write_bytes(head.ljust(0x100, b"\0") + self.code + self.data)
        (self.generated / "shard.cpp").write_text("erzeugt")
        (self.package / "harmlos.bin").write_bytes(rand.randbytes(100000))

    def finds(self, data=None, name="datei.bin"):
        if data is not None: (self.package / name).write_bytes(data)
        return " ".join(pruefen.check(self.package, self.disc, self.generated)[0])

    def test_sauber(self): self.assertEqual(self.finds(), "")
    def test_code_in_jeder_lage(self):
        for shift in range(8):
            with self.subTest(shift): self.assertIn("Maschinencode", self.finds(b"x" * (1000 + shift) + self.code[37:37 + 63]))
    def test_daten(self): self.assertIn("Stücke Daten", self.finds(b"vorn" + self.data[100:200]))
    def test_ganze_datei(self): self.assertIn("Datei von der Disc", self.finds((self.disc / "sys/main.dol").read_bytes()))
    def test_erzeugte_datei(self): self.assertIn("vom Übersetzer erzeugt", self.finds(b"erzeugt"))
    def test_funktionsname(self): self.assertIn("übersetzter Funktionen", self.finds(b"\0func_80123456\0"))
    def test_name(self): self.assertIn("verbotener Name", self.finds(b"abc", "bild.brres"))
    def test_schluessel(self): self.assertIn("Schlüssel", self.finds(b"-----BEGIN RSA " + b"PRIVATE KEY-----\n" + b"QUJD" * 40))
    def test_wii_schluessel(self):
        for key in pruefen.schluessel.keys():
            for data in (b"ab" + key + b"c", key.hex().encode(), ", ".join(f"0x{b:02X}" for b in key).encode()): self.assertIn("Wii-Schlüssel", self.finds(data))
    def test_privater_pfad(self):
        for form in ("utf-8", "utf-16le"): self.assertIn("privater Pfad", self.finds(b"xy" + f"{Path.home()}/a.cpp".encode(form)))


if __name__ == "__main__":
    unittest.main()
