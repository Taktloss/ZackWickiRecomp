"""Texte der Pakete: jeder Text aus dem Quelltext steht in texte.tsv, in allen Sprachen, mit denselben Platzhaltern und nur Zeichen aus der Schrift."""
import re, unittest
from pathlib import Path

PAKET = Path(__file__).resolve().parent.parent / "paket"
ROWS = [line.split("\t") for line in (PAKET / "texte.tsv").read_text(encoding="utf-8").splitlines()]


def used():
    text = (PAKET / "starter/starter.cpp").read_text(encoding="utf-8")
    text = re.sub(r'"\n\s*"', "", text)   # zusammengesetzte Zeichenketten
    found = {m for call in re.findall(r'\bT\(((?:[^()"]|"(?:[^"\\]|\\.)*"|\(\))*)', text) for m in re.findall(r'"((?:[^"\\]|\\.)*)"', call)}
    for name in ("Programm.cs", "Disc.cs"):
        text = (PAKET / "einrichtung" / name).read_text(encoding="utf-8")
        found |= set(re.findall(r'(?:Meldung|Abweichung|\bT)\("((?:[^"\\]|\\.)*)"|', text)) | set(re.findall(r'Say\([^"\n]*"([^"]*)"', text))
        found |= set(re.findall(r'\bziel, "([^"]*)"\);', text))
    return found - {"", "--kerne: Zahl ab 1"}


class Texte(unittest.TestCase):
    def test_vollstaendig(self):
        self.assertEqual({len(row) for row in ROWS}, {5}); self.assertTrue(all(cell.strip() for row in ROWS for cell in row))
        self.assertEqual(len({row[0] for row in ROWS}), len(ROWS))
    def test_platzhalter(self):
        for row in ROWS:
            for cell in row[1:]: self.assertEqual(sorted(re.findall(r"\{\d\}|\\n", cell)), sorted(re.findall(r"\{\d\}|\\n", row[0])), cell)
    def test_quelltext_und_tabelle_gleich(self):
        table = {row[0] for row in ROWS[1:]}
        self.assertGreater(len(used()), 40)
        self.assertEqual(used() - table, set(), "fehlt in texte.tsv"); self.assertEqual(table - used(), set(), "nicht mehr benutzt")
    def test_zeichen(self):   # Bereich kRanges in starter.cpp
        self.assertEqual({c for row in ROWS for cell in row for c in cell if ord(c) > 0xFF and c not in "–—…"}, set())


if __name__ == "__main__":
    unittest.main()
