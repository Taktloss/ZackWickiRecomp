"""Schwuenge der virtuellen Fernbedienung: schnelles Druecken darf keine verlieren."""
import os, subprocess, tempfile, unittest
WURZEL = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
QUELLE = r"""
#include "virtual_swing.h"
#include <cstdio>
#include <cstdlib>
using Wiimote::SwingQueue; using Wiimote::Vec3;
// argv: Abstand der Tastendruecke in ms, Anzahl. Zaehlt die Schwuenge (Vorzeichenwechsel von plus nach minus).
int main(int, char** v) {
    const int gap = std::atoi(v[1]), count = std::atoi(v[2]); SwingQueue swing; int strokes = 0, last = 0;
    for (int ms = 1; ms < gap * count + 2000; ms += 5) {
        const bool pressed = (ms - 1) % gap < 5 && (ms - 1) / gap < count;
        const float g = swing.Update(pressed, Vec3{0, 0, 1}, static_cast<uint64_t>(ms) * 1000).z;
        const int sign = g > 0.5f ? 1 : g < -0.5f ? -1 : 0;
        if (sign < 0 && last > 0) ++strokes;
        if (sign != 0) last = sign;
    }
    std::printf("%d", strokes);
}
"""
class Schwuenge(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ordner = tempfile.TemporaryDirectory(); p = cls.ordner.name; cls.exe = p + "/schwung"
        with open(p + "/t.cpp", "w") as f: f.write(QUELLE)
        subprocess.run(["clang++", "-std=c++20", "-O1", "-I", WURZEL + "/engine/wiicompiled/runtime/include", p + "/t.cpp", "-o", cls.exe], check=True)
    @classmethod
    def tearDownClass(cls): cls.ordner.cleanup()
    def zahl(self, abstand, anzahl): return int(subprocess.check_output([self.exe, str(abstand), str(anzahl)]))
    def test_einzelne(self): self.assertEqual(self.zahl(500, 3), 3)
    def test_schnell(self): self.assertEqual(self.zahl(200, 2), 2)       # der zweite Druck faellt in den ersten Schwung
    def test_haemmern(self): self.assertGreaterEqual(self.zahl(150, 20), 11)   # 3 s lang ohne Luecke, danach Schluss
    def test_hoert_auf(self): self.assertLessEqual(self.zahl(150, 20), 13)
if __name__ == "__main__": unittest.main()
