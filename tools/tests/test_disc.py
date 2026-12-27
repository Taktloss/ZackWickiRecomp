"""Tests fuer tools/disc.py mit kleinen, selbst gebauten Discs."""
import contextlib, hashlib, io, random, sys, tempfile, unittest
from pathlib import Path
from unittest import mock

sys.path[:0] = [str(Path(__file__).resolve().parent), str(Path(__file__).resolve().parent.parent)]
import disc
import test_nkit


class Disc(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory(); self.addCleanup(folder.cleanup)
        self.root = Path(folder.name)
        self.image = self.root / "a.iso"
        self.image.write_bytes(test_nkit.gcz(test_nkit.image()))   # falsche Endung mit Absicht
        sums = self.root / "sums"
        sums.write_text("".join(f"{hashlib.sha1(data).hexdigest()}  {name}\n" for name, data in test_nkit.FILES.items()))
        for name, value in (("MAIN_DOL", hashlib.sha256(test_nkit.dol()).hexdigest()), ("CHECKSUMS", sums), ("GAME_ID", "TEST01")):
            patch = mock.patch.object(disc, name, value); patch.start(); self.addCleanup(patch.stop)

    def test_nkit_then_folder(self):
        self.assertEqual(disc.read(self.image, self.root / "x"), ("NKit 1", 4, []))
        self.assertEqual(disc.read(self.root / "x", self.root / "y"), ("Ordner", 4, []))

    def test_changed_file_is_named(self):
        disc.read(self.image, self.root / "x")
        (self.root / "x/files/a.bin").write_bytes(b"hallO")
        self.assertEqual(disc.read(self.root / "x", self.root / "y")[2], ["a.bin"])
        with contextlib.redirect_stdout(io.StringIO()) as text: disc.main([str(self.root / "x"), str(self.root / "z")])
        self.assertIn("WARNUNG: 1 Dateien", text.getvalue())

    def rejected(self, source, text):
        with self.assertRaisesRegex(disc.DiscError, text): disc.read(source, self.root / "out")
        self.assertFalse((self.root / "out").exists())
        self.assertEqual([p.name for p in self.root.iterdir() if p.name.startswith("out")], [])

    def test_missing_file(self):
        disc.read(self.image, self.root / "x")
        (self.root / "x/files/dir/b.bin").unlink()
        self.rejected(self.root / "x", "Datei fehlt")

    def test_other_version(self):
        with mock.patch.object(disc, "MAIN_DOL", "0" * 64): self.rejected(self.image, "nicht unterstützt")

    def test_empty_header(self):
        disc.read(self.image, self.root / "x"); (self.root / "x/sys/boot.bin").write_bytes(b"")
        self.rejected(self.root / "x", "Disc-Kopf")

    def test_target_inside_source(self):
        disc.read(self.image, self.root / "x")
        with self.assertRaisesRegex(disc.DiscError, "nicht im Quellordner"): disc.read(self.root / "x", self.root / "x/files/neu")

    def test_random_damage_always_gives_a_message(self):
        good = {"gcz": test_nkit.gcz(test_nkit.image()), "iso": test_nkit.image()}
        dice = random.Random(1)
        for number in range(400):
            kind = dice.choice(list(good)); data = bytearray(good[kind])
            spots = range(32 + 12 * 36) if kind == "gcz" else [*range(0x40000, 0x40030), *range(0x502A4, 0x502C0), *range(0x70420, 0x70430), *range(0x73000, 0x73100), *range(0x73800, 0x73870)]
            for _ in range(3): data[dice.choice(spots)] = dice.randrange(256)
            (self.root / "k").write_bytes(data)
            try: disc.read(self.root / "k", self.root / f"o{number}", any_version=True)
            except disc.DiscError: self.assertFalse((self.root / f"o{number}").exists())

    def test_unknown_file(self):
        (self.root / "b.iso").write_bytes(bytes(5000)); self.rejected(self.root / "b.iso", "keine Wii-Disc")
        (self.root / "c.iso").write_bytes(b""); self.rejected(self.root / "c.iso", "keine Wii-Disc")

    def test_nodtool_failure_is_explained(self):
        (self.root / "d.wbfs").write_bytes(b"WBFS" + bytes(5000))
        for tool in ("/bin/false", "/bin/true"):   # auch Erfolg ohne Ergebnis zaehlt als Fehler
            with mock.patch.object(disc, "NODTOOL", Path(tool)): self.rejected(self.root / "d.wbfs", "unvollständig")


if __name__ == "__main__":
    unittest.main()
