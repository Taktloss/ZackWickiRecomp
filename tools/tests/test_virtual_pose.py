"""Haltungen der virtuellen Fernbedienung: Schwerkraft je Haltung und das Zaehlen von Kreisen (Kurbel)."""
import os, subprocess, tempfile, unittest
WURZEL = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
QUELLE = r"""
#include "virtual_pose.h"
#include <cstdio>
#include <cstdlib>
using namespace Wiimote;
// "g" Rolle Nicken Neigung: Schwerkraft.  "k" Runden Schritte: im Kreis.  "l": gerade hin und her
int main(int, char** v) {
    const float a = std::atof(v[2]), b = std::atof(v[3]);
    if (v[1][0] == 'g') { const Vec3 g = Pose{a, b, (float)std::atof(v[4])}.Gravity(); std::printf("%.3f %.3f %.3f", g.x + 0.0f, g.y, g.z); return 0; }
    CircleTracker t; float sum = 0; const int n = std::abs((int)(a * b));
    for (int i = 0; i <= n; ++i) {
        const float w = 6.2831853f * i / b * (a < 0 ? -1 : 1);
        sum += v[1][0] == 'k' ? t.Update(3 + 0.3f * std::cos(w), 0.3f * std::sin(w)) : t.Update(std::sin(w), 0.5f * std::sin(w));
    }
    std::printf("%.1f", sum);
}
"""
class Haltungen(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ordner = tempfile.TemporaryDirectory(); p = cls.ordner.name; cls.exe = p + "/haltung"
        with open(p + "/t.cpp", "w") as f: f.write(QUELLE)
        subprocess.run(["clang++", "-std=c++20", "-O1", "-I", WURZEL + "/engine/wiicompiled/runtime/include", p + "/t.cpp", "-o", cls.exe], check=True)
    @classmethod
    def tearDownClass(cls): cls.ordner.cleanup()
    def lauf(self, *a): return [float(x) for x in subprocess.check_output([self.exe, *map(str, a)]).split()]
    def nah(self, a, b):
        for x, y in zip(a, b, strict=True): self.assertAlmostEqual(x, y, places=2)
    def test_flach(self): self.nah(self.lauf("g", 0, 0, 0), [0, 0, 1])
    def test_gerollt(self): self.nah(self.lauf("g", 90, 0, 0), [1, 0, 0])
    def test_aufrecht(self): self.nah(self.lauf("g", 0, 90, 0), [0, 1, 0])
    def test_aufrecht_geneigt(self): self.nah(self.lauf("g", 0, 90, 90), [1, 0, 0])          # giessen
    def test_aufrecht_gekippt(self): self.nah(self.lauf("g", 0, 120, 0), [0, 0.866, -0.5])   # zum Spieler
    def test_quer_schief(self): self.nah(self.lauf("g", 90, 0, 30), [0.866, -0.5, 0])
    def test_kurbel_rechts(self): self.assertAlmostEqual(self.lauf("k", 5, 40, 0)[0], 1800, delta=30)
    def test_kurbel_links(self): self.assertAlmostEqual(self.lauf("k", -5, 40, 0)[0], -1800, delta=30)
    def test_hin_und_her(self): self.assertEqual(self.lauf("l", 5, 40, 0)[0], 0)
if __name__ == "__main__": unittest.main()
