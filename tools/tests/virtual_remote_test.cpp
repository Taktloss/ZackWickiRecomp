// Spielt die Seite des Spiels: verbinden, Nunchuk erkennen, Schluessel setzen, Datenberichte lesen.
#include "virtual_remote.h"

#include <cstdio>
#include <cstdlib>

using namespace Wiimote;
#define PRUEFE(x) do { if (!(x)) { std::printf("Zeile %d: %s\n", __LINE__, #x); std::exit(1); } } while (0)
using Bytes = std::vector<uint8_t>;

static VirtualRemote r;
static VirtualInput in;
static void Send(Bytes b) { b.resize(b[0] == 0x16 ? 22 : b.size()); r.HandleOutput(b.data(), b.size()); }
static Bytes Next(uint64_t t = 1) { Bytes b; PRUEFE(r.NextReport(in, t, b)); return b; }

int main() {
    Bytes b;
    PRUEFE(!r.NextReport(in, 1, b)); // ohne Auftrag kein Bericht
    Send({0x11, 0x12});
    PRUEFE((Next() == Bytes{0x22, 0, 0, 0x11, 0}));
    Send({0x15, 0});
    PRUEFE((Next() == Bytes{0x20, 0, 0, 0x12, 0, 0, 0xC8})); // Lampe 1, Nunchuk steckt
    // Kalibrierung: Pruefsumme wie im echten Speicher
    Send({0x17, 0, 0, 0, 0x16, 0, 10});
    b = Next(); PRUEFE(b[0] == 0x21 && b[3] == 0x90 && b[5] == 0x16);
    uint8_t sum = 0x55; for (int i = 6; i < 15; ++i) sum += b[i]; PRUEFE(sum == b[15]);
    // Ungueltige Adressen
    Send({0x17, 0, 0, 0x17, 0, 0, 1}); PRUEFE((Next()[3] & 15) == 8);
    Send({0x17, 4, 0xA6, 0, 0xFA, 0, 6}); PRUEFE((Next()[3] & 15) == 7); // kein MotionPlus
    // Lange Lesezugriffe kommen in Stuecken
    Send({0x17, 0, 0, 0, 0, 0, 0x2A});
    PRUEFE(Next()[3] == 0xF0); PRUEFE(Next()[3] == 0xF0); PRUEFE(Next()[3] == 0x90);
    // Unverschluesselt: Kennung des Nunchuks
    Send({0x16, 4, 0xA4, 0, 0xF0, 1, 0x55}); PRUEFE(Next()[4] == 0);
    Send({0x16, 4, 0xA4, 0, 0xFB, 1, 0x00}); PRUEFE(Next()[4] == 0);
    Send({0x17, 4, 0xA4, 0, 0xFA, 0, 6});
    b = Next(); PRUEFE((Bytes(b.begin() + 6, b.begin() + 12) == Bytes{0, 0, 0xA4, 0x20, 0, 0}));
    // Datenbericht 0x35: Tasten, Lage, Nunchuk
    Send({0x12, 4, 0x35});
    in.buttons = RemoteButton::A | RemoteButton::Plus; in.stickX = 1; in.c = true;
    b = Next(1'000'000);
    PRUEFE(b.size() == 22 && (b[1] & 0x1F) == 0x10 && (b[2] & 0x9F) == 0x08);
    PRUEFE(b[3] == 0x80 && b[4] == 0x80 && b[5] == 0x9A);
    PRUEFE(b[6] == 0xE0 && b[7] == 0x80 && b[10] == 0xB3 && (b[11] & 3) == 1);
    PRUEFE(!r.NextReport(in, 1'001'000, b)); // hoechstens alle 5 ms
    Next(1'005'000);
    Send({0x12, 0, 0x37}); // nur bei Aenderung
    PRUEFE(Next(2'000'000).size() == 22);
    PRUEFE(!r.NextReport(in, 2'100'000, b));
    in.z = true; PRUEFE(r.NextReport(in, 2'200'000, b) && (b[21] & 3) == 0);
    // Alle Berichtsarten haben die Laenge der Hardware
    const int sizes[][2] = {{0x30, 3}, {0x31, 6}, {0x32, 11}, {0x33, 18}, {0x34, 22}, {0x35, 22}, {0x36, 22}, {0x37, 22}, {0x3D, 22}};
    uint64_t t = 3'000'000;
    for (auto& s : sizes) { Send({0x12, 4, uint8_t(s[0])}); b = Next(t += 10'000); PRUEFE(b[0] == s[0] && int(b.size()) == s[1]); }
    // Unbekannter Schluessel wird gemeldet
    Send({0x16, 4, 0xA4, 0, 0x40, 16, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}); Next();
    PRUEFE(r.KeyRejected());
    r.Reset(); PRUEFE(!r.KeyRejected() && !r.NextReport(in, t + 1, b));
    std::puts("ok");
}
