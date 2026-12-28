"""Menue und Hinweise im Spiel: jeder Text aus L(…) steht genau einmal in menu_texts.inc, mit denselben Platzhaltern und Zeichen der Schrift."""
import re, unittest
from pathlib import Path

SRC = Path(__file__).resolve().parent.parent.parent / "engine/wiicompiled/runtime/src"
TEXT = r'"(?:[^"\\]|\\.)*"'
JOINED = rf"{TEXT}(?:\s*{TEXT})*"


def plain(literal): return "".join(part[1:-1] for part in re.findall(TEXT, literal))


ROWS = [tuple(plain(cell) for cell in re.findall(TEXT, line)) for line in (SRC / "menu_texts.inc").read_text(encoding="utf-8").splitlines() if line.startswith("{")]


def used():
    found = set()
    for name in ("setup_menu.cpp", "control_hint.cpp", "settings_overlay.cpp", "main.cpp"):
        found |= {plain(m) for m in re.findall(rf"\bL\(\s*({JOINED})\s*,", (SRC / name).read_text(encoding="utf-8"))}
    overlay = (SRC / "settings_overlay.cpp").read_text(encoding="utf-8")
    for start, end in (("kGerman[] = {", "}};"), ("kSetupPages{{", "}};"), ("kResolutions = {{", "}};")):   # Tabellen, die an L() gehen
        part = overlay[overlay.index(start) + len(start):]
        found |= {plain(m) for m in re.findall(rf"\{{({TEXT}), {TEXT}", part[:part.index(end) + 1])}
    actions = (SRC / "wiimote/virtual_bindings.cpp").read_text(encoding="utf-8")
    found |= {plain(m) for m in re.findall(rf'^    \{{"[a-z_]+", ({TEXT}), {TEXT}, ', actions, re.M)}
    return {text for text in found if re.search(r"[A-Za-z]{2}|\d[.:]\d", text)}   # "A", "2x" bleiben ueberall gleich


class Menuetexte(unittest.TestCase):
    def test_tabelle(self):
        self.assertEqual({len(row) for row in ROWS}, {4}); self.assertTrue(all(cell for row in ROWS for cell in row))
        self.assertEqual(len({row[0] for row in ROWS}), len(ROWS))
    def test_quelltext_und_tabelle_gleich(self):
        self.assertGreater(len(used()), 180)
        table = {row[0] for row in ROWS}
        self.assertEqual(used() - table - {"HOME", "1x (Wii)"}, set(), "fehlt in menu_texts.inc"); self.assertEqual(table - used(), set(), "nicht mehr benutzt")
    def test_platzhalter(self):
        for row in ROWS:
            for cell in row[1:]: self.assertEqual(re.findall(r"%[a-z]|\\n", cell), re.findall(r"%[a-z]|\\n", row[0]), cell)
    def test_zeichen(self):   # Bereich kRanges in setup_menu.cpp
        self.assertEqual({c for row in ROWS for cell in row for c in cell if ord(c) > 0xFF and c not in "–—…"}, set())


if __name__ == "__main__":
    unittest.main()
