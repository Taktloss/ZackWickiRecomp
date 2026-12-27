"""Lautsprecher der Fernbedienung: Entpacken, Tonhoehe, Lautstaerke, Stummschalten, kein Uebersteuern."""
import math, os, struct, subprocess, tempfile, unittest
WURZEL = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
QUELLE = r"""
#include "remote_speaker.h"
#include <cstdio>
#include <iterator>
#include <vector>
// Eingabe: Laenge, Bericht, ...; Laenge 0 = 107 Bilder mischen (stdin). v[1] Lautstaerke, v[2] Pegel des Spieltons
int main(int, char** v) {
    Wiimote::RemoteSpeaker s; s.SetVolume(std::atof(v[1])); const bool echt = std::atoi(v[3]), pc = std::atoi(v[4]); s.SetAlwaysPc(pc); int n; std::vector<uint8_t> b(64);
    while ((n = std::getchar()) != EOF) {
        if (n) { std::fread(b.data(), 1, n, stdin); s.Output(b.data(), n, s.OnPc(echt)); continue; }
        std::vector<int16_t> o(214, (int16_t)std::atoi(v[2])); s.Mix(o.data(), 107, 32000); std::fwrite(o.data(), 2, 214, stdout);
    }
}
"""
def packe(werte):
    """Yamaha-ADPCM, Gegenstueck zum Entpacken"""
    wert, stufe, aus = 0, 127, []
    for w in werte:
        d = w - wert; g = min(7, abs(d) * 4 // stufe); aus.append(g | (8 if d < 0 else 0))
        wert += (-1 if d < 0 else 1) * (stufe * (2 * g + 1) // 8); wert = max(-32768, min(32767, wert))
        stufe = max(127, min(24576, stufe * [230, 230, 230, 230, 307, 409, 512, 614][g] >> 8))
    return bytes(a << 4 | b for a, b in zip(aus[::2], aus[1::2]))
AN, LAUT = bytes([0x14, 4]), lambda v, f=0: bytes([0x16, 4, 0xA2, 0, 1, 7, 0, f, 0xD0, 7, v, 0, 0])
class Lautsprecher(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.ordner = tempfile.TemporaryDirectory(); p = cls.ordner.name; cls.exe = p + "/ton"
        with open(p + "/t.cpp", "w") as f: f.write(QUELLE)
        subprocess.run(["clang++", "-std=c++20", "-O1", "-Wall", "-Werror", "-I", WURZEL + "/engine/wiicompiled/runtime/include", p + "/t.cpp", "-o", cls.exe], check=True)
    @classmethod
    def tearDownClass(cls): cls.ordner.cleanup()
    def lauf(self, vorweg, daten, gain=1, spiel=0, echt=0, pc=0):
        """Pakete zu 20 Byte im Takt von 6000 Hz, dazwischen mischen; gibt den linken Kanal zurueck"""
        aus = b"".join(bytes([len(r)]) + r for r in vorweg)
        for i in range(0, len(daten), 20):
            t = daten[i:i + 20]; aus += bytes([22, 0x18, len(t) << 3]) + t.ljust(20, b"\0") + b"\0" * 2
        roh = subprocess.run([self.exe, *map(str, (gain, spiel, echt, pc))], input=aus + b"\0" * 20, capture_output=True, check=True).stdout
        w = struct.unpack("<%dh" % (len(roh) // 2), roh); self.assertEqual(w[::2], w[1::2]); return w[::2]
    def sinus(self, hz=400, hoehe=1200): return packe([int(hoehe * math.sin(2 * math.pi * hz * i / 6000)) for i in range(6000)])
    def test_tonhoehe(self):
        w = self.lauf([AN, LAUT(64)], self.sinus())[8000:24000]
        self.assertAlmostEqual(sum(a < 0 <= b for a, b in zip(w, w[1:])) * 2, 400, delta=6)
        self.assertGreater(max(w), 4000); self.assertLess(max(w), 5200)
    def test_halbe_lautstaerke(self):
        a, b = max(self.lauf([AN, LAUT(64)], self.sinus())), max(self.lauf([AN, LAUT(32)], self.sinus()))
        self.assertAlmostEqual(b / a, 0.5, delta=0.05)
    def test_regler(self): self.assertEqual(set(self.lauf([AN, LAUT(64)], self.sinus(), gain=0)), {0})
    def test_stumm(self): self.assertEqual(set(self.lauf([AN, LAUT(64), bytes([0x19, 4])], self.sinus())), {0})
    def test_aus(self): self.assertEqual(set(self.lauf([LAUT(64)], self.sinus())), {0})
    def test_kein_ueberlauf(self): self.assertGreater(min(self.lauf([AN, LAUT(64)], self.sinus(hoehe=20000), spiel=15000)), 0)
    def test_endet_still(self): self.assertEqual(self.lauf([AN, LAUT(64)], self.sinus()[:200])[-500:], (0,) * 500)
    def test_echte_fernbedienung_spielt_selbst(self): self.assertEqual(set(self.lauf([AN, LAUT(64)], self.sinus(), echt=1)), {0})
    def test_echte_aber_immer_pc(self): self.assertGreater(max(self.lauf([AN, LAUT(64)], self.sinus(), echt=1, pc=1)), 4000)
    def test_kein_spiegelton(self):
        """2770 Hz darf nicht auch bei 3230 Hz klingen"""
        w = self.lauf([AN, LAUT(64)], self.sinus(hz=2770))[8000:24000]
        staerke = lambda hz: math.hypot(sum(x * math.cos(2 * math.pi * hz * i / 32000) for i, x in enumerate(w)), sum(x * math.sin(2 * math.pi * hz * i / 32000) for i, x in enumerate(w)))
        self.assertGreater(staerke(2770), 10 * staerke(3230))
