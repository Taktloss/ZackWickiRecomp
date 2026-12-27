"""Tests fuer tools/map_us_eu.py mit erfundenen Funktionslisten."""
import contextlib, io, sys, tempfile, unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import map_us_eu


class Map(unittest.TestCase):
    def test_missing_function_shifts_the_rest(self):
        us = [(0x100, 8, "a"), (0x108, 12, "weg"), (0x114, 20, "b"), (0x128, 24, "c")]
        eu = [(0x200, 8, "fn_00000200"), (0x208, 20, "b"), (0x21C, 24, "fn_0000021C")]
        self.assertEqual([(u[2], e[0]) for u, e, _ in map_us_eu.align(us, eu)], [("a", 0x200), ("b", 0x208), ("c", 0x21C)])

    def test_changed_size_is_not_mapped(self):
        self.assertEqual(map_us_eu.align([(0x100, 8, "a")], [(0x200, 12, "x")]), [])

    def test_second_entry_is_split(self):
        self.assertEqual(map_us_eu.split_second_entries([(0x100, 12, "a")], {0x104}), [(0x100, 4, "a"), (0x104, 8, "fn_00000104")])

    def test_names_with_address_are_placeholders(self):
        for name in ("fn_80001234", "dtor_800A0000", "bar_80001234"): self.assertTrue(map_us_eu.PLACEHOLDER.search(name), name)
        self.assertFalse(map_us_eu.PLACEHOLDER.search("KPADRead"))


    def test_placeholder_names_do_not_reach_the_result(self):
        with tempfile.TemporaryDirectory() as folder:
            root = Path(folder)
            row = "{} = .text:0x{:08X}; // type:function size:0x{:X}\n"
            (root / "us").write_text(row.format("fn_80001000", 0x80001000, 8) + row.format("KPADRead", 0x80001008, 12))
            (root / "eu").write_text(row.format("fn_80002000", 0x80002000, 8) + row.format("fn_80002008", 0x80002008, 12))
            (root / "dol").write_bytes(bytes(0x100))
            with contextlib.redirect_stdout(io.StringIO()): map_us_eu.main(root / "us", root / "eu", root / "dol", root / "out")
            rows = [line.split()[:4] for line in (root / "out").read_text().splitlines() if line[0] != "#"]
        self.assertEqual(rows, [["80001008", "80002008", "C", "KPADRead"]])


if __name__ == "__main__":
    unittest.main()
