"""Tests fuer tools/disc.py mit kleinen, selbst gebauten Discs."""
import contextlib, hashlib, io, sys, tempfile, unittest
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

    def test_unknown_file(self):
        (self.root / "b.iso").write_bytes(bytes(5000)); self.rejected(self.root / "b.iso", "keine Wii-Disc")
        (self.root / "c.iso").write_bytes(b""); self.rejected(self.root / "c.iso", "keine Wii-Disc")

    def test_nodtool_failure_is_explained(self):
        (self.root / "d.wbfs").write_bytes(b"WBFS" + bytes(5000))
        for tool in ("/bin/false", "/bin/true"):   # auch Erfolg ohne Ergebnis zaehlt als Fehler
            with mock.patch.object(disc, "NODTOOL", Path(tool)): self.rejected(self.root / "d.wbfs", "unvollständig")


if __name__ == "__main__":
    unittest.main()
