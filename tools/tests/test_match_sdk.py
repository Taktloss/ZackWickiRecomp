"""Tests fuer tools/match_sdk.py und make_region_table.py mit erfundenem Maschinencode."""
import struct, sys, tempfile, unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import make_region_table, match_sdk

BLR, NOP = 0x4E800020, 0x60000000
MAIN = [0x3C608040, 0x80630010, 0x808D0020, 0x48000041, 0x7C631A14, 0x38630001, BLR]   # lis/lwz, lwz r13, bl, Rechnung


def game(folder, base, functions, sda):
    words = [w for f in functions for w in f]
    text = b"".join(struct.pack(">I", w) for w in words)
    head = bytearray(0x100)
    struct.pack_into(">I", head, 0x00, 0x100); struct.pack_into(">I", head, 0x48, base); struct.pack_into(">I", head, 0x90, len(text))
    (folder / "work/disc/sys").mkdir(parents=True); (folder / "work/disc/sys/main.dol").write_bytes(bytes(head) + text)
    at, lines = base, []
    for f in functions:
        lines.append(f"fn_{at:08X} = .text:0x{at:08X}; // type:function size:0x{4 * len(f):X}\n"); at += 4 * len(f)
    (folder / "symbols").write_text("".join(lines))
    return match_sdk.Game(folder, folder / "symbols", {13: sda, 2: sda})


class Match(unittest.TestCase):
    def setUp(self):
        temp = tempfile.TemporaryDirectory(); self.addCleanup(temp.cleanup); self.root = Path(temp.name)

    def pair(self, right):
        small = [[NOP, BLR], [NOP, BLR]]
        return (game(self.root / "a", 0x80004000, [MAIN, *small], 0x80500000), game(self.root / "b", 0x80006000, right, 0x80600000))

    def test_same_code_at_other_addresses(self):
        other = [0x3C608050, 0x80630444, 0x808D0100, 0x48001001, *MAIN[4:]]   # andere Adressen, gleiche Befehle
        a, b = self.pair([[BLR], other, [NOP, BLR], [NOP, BLR]])
        found = match_sdk.align(a, b, 0x80004000, 0x80005000)[0]
        self.assertEqual({k: v[0] for k, v in found.items()}, {0x80004000: 0x80006004, 0x8000401C: 0x80006020, 0x80004024: 0x80006028})
        self.assertEqual([x for _, x in a.scan(0x80004000)[1]], [0x80400010, 0x80500020])
        self.assertEqual([x for _, x in b.scan(0x80006004)[1]], [0x80500444, 0x80600100])

    def test_different_constant_is_another_function(self):
        a, b = self.pair([[*MAIN[:5], 0x38630002, BLR]])
        self.assertEqual(match_sdk.align(a, b, 0x80004000, 0x80005000)[0], {})

    def test_names(self):
        self.assertIn("DVDReadPrio", match_sdk.variants("DVD::ReadPrio"))
        self.assertIn("__GXSetVAT", match_sdk.variants("__GX::SetVAT"))


class RegionTable(unittest.TestCase):
    def test_rows(self):
        text = make_region_table.build([("80000010", "80000020", "f")], [("80000100", "8000010F", "80000080", "d")], set())
        self.assertEqual(text, "MKW_REGION_RANGE(Rtzp08, 80000010, 80000010, +0x10)\nMKW_REGION_RANGE(Rtzp08, 80000100, 8000010F, -0x80)\n")

    def test_skipped_and_missing(self):
        self.assertEqual(make_region_table.build([("80000010", "80000020", "f"), ("80000014", "--------", "g")], [], {0x80000010}), "")

    def test_double_target(self):
        with self.assertRaisesRegex(ValueError, "Doppeltes Ziel"):
            make_region_table.build([("80000010", "80000020", "f"), ("80000014", "80000020", "g")], [], set())


if __name__ == "__main__":
    unittest.main()
