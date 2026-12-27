// PNG-lose Haelfte von tools/hd_texturen.py: rohe RGBA8-Bilder -> DDS (BC7, Modus 6) mit allen Verkleinerungsstufen.
// bc7 AUFTRAEGE: je Zeile "roh.rgba BREITE HOEHE ziel.dds". Modus 6 hat eine Farbachse je 4x4-Block mit 16 Stufen und Alpha,
// das reicht fuer vergroesserte Texturen, weil sich in 4x4 Punkten kaum mehr als zwei Farben begegnen.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

struct Image { int w, h; std::vector<uint8_t> px; };
static const int kWeights[16] = {0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64};

struct Ends { int c[2][4]; int p[2]; };
static void Quantize(const float e[2][4], Ends& q) {
    for (int i = 0; i < 2; ++i) {
        float best = 1e30f;
        for (int p = 0; p < 2; ++p) {
            int c[4]; float err = 0;
            for (int k = 0; k < 4; ++k) {
                c[k] = std::clamp(static_cast<int>(std::lround((e[i][k] - p) / 2)), 0, 127);
                const float d = static_cast<float>(c[k] * 2 + p) - e[i][k]; err += d * d;
            }
            if (e[i][3] >= 254.5f && p == 0) err += 1e6f; // deckend bleibt deckend
            if (err < best) { best = err; q.p[i] = p; std::memcpy(q.c[i], c, sizeof c); }
        }
    }
}
static float Assign(const uint8_t* b, const Ends& q, int idx[16]) {
    int pal[16][4];
    for (int i = 0; i < 16; ++i) for (int k = 0; k < 4; ++k)
        pal[i][k] = ((64 - kWeights[i]) * (q.c[0][k] * 2 + q.p[0]) + kWeights[i] * (q.c[1][k] * 2 + q.p[1]) + 32) >> 6;
    float total = 0;
    for (int n = 0; n < 16; ++n) {
        int best = 1 << 30;
        for (int i = 0; i < 16; ++i) {
            int d = 0;
            for (int k = 0; k < 4; ++k) { const int v = pal[i][k] - b[n * 4 + k]; d += v * v; }
            if (d < best) { best = d; idx[n] = i; }
        }
        total += static_cast<float>(best);
    }
    return total;
}
static void Block(const uint8_t* b, uint8_t out[16]) {
    float mean[4] = {}, cov[4][4] = {};
    for (int n = 0; n < 16; ++n) for (int k = 0; k < 4; ++k) mean[k] += b[n * 4 + k] / 16.0f;
    for (int n = 0; n < 16; ++n) for (int i = 0; i < 4; ++i) for (int k = 0; k < 4; ++k)
        cov[i][k] += (b[n * 4 + i] - mean[i]) * (b[n * 4 + k] - mean[k]);
    float axis[4] = {1, 1, 1, 1};
    for (int r = 0; r < 8; ++r) {
        float v[4] = {}, len = 0;
        for (int i = 0; i < 4; ++i) { for (int k = 0; k < 4; ++k) v[i] += cov[i][k] * axis[k]; len = std::max(len, std::fabs(v[i])); }
        if (len < 1e-6f) break;
        for (int i = 0; i < 4; ++i) axis[i] = v[i] / len;
    }
    float norm = 0; for (float a : axis) norm += a * a; norm = std::sqrt(norm); for (float& a : axis) a /= norm;
    float lo = 0, hi = 0;
    for (int n = 0; n < 16; ++n) {
        float t = 0; for (int k = 0; k < 4; ++k) t += (b[n * 4 + k] - mean[k]) * axis[k];
        lo = std::min(lo, t); hi = std::max(hi, t);
    }
    float e[2][4];
    for (int k = 0; k < 4; ++k) { e[0][k] = std::clamp(mean[k] + lo * axis[k], 0.f, 255.f); e[1][k] = std::clamp(mean[k] + hi * axis[k], 0.f, 255.f); }
    Ends best; int idx[16]; Quantize(e, best); float err = Assign(b, best, idx);
    for (int r = 0; r < 2 && err > 0; ++r) { // Endpunkte zu den gewaehlten Stufen neu ausrechnen
        float aa = 0, ab = 0, bb = 0, ax[4] = {}, bx[4] = {};
        for (int n = 0; n < 16; ++n) {
            const float w = kWeights[idx[n]] / 64.0f, v = 1 - w; aa += v * v; ab += v * w; bb += w * w;
            for (int k = 0; k < 4; ++k) { ax[k] += v * b[n * 4 + k]; bx[k] += w * b[n * 4 + k]; }
        }
        const float det = aa * bb - ab * ab; if (std::fabs(det) < 1e-4f) break;
        for (int k = 0; k < 4; ++k) {
            e[0][k] = std::clamp((ax[k] * bb - bx[k] * ab) / det, 0.f, 255.f); e[1][k] = std::clamp((bx[k] * aa - ax[k] * ab) / det, 0.f, 255.f);
        }
        Ends q; int j[16]; Quantize(e, q); const float now = Assign(b, q, j);
        if (now >= err) break;
        err = now; best = q; std::memcpy(idx, j, sizeof idx);
    }
    if (idx[0] >= 8) { // das oberste Bit des ersten Punkts wird nicht gespeichert
        std::swap(best.p[0], best.p[1]); for (int k = 0; k < 4; ++k) std::swap(best.c[0][k], best.c[1][k]);
        for (int& i : idx) i = 15 - i;
    }
    uint64_t v[2] = {}; int at = 0;
    const auto put = [&](uint64_t x, int bits) { for (int i = 0; i < bits; ++i, ++at) v[at >> 6] |= (x >> i & 1) << (at & 63); };
    put(64, 7);
    for (int k = 0; k < 4; ++k) for (int i = 0; i < 2; ++i) put(static_cast<uint64_t>(best.c[i][k]), 7);
    put(static_cast<uint64_t>(best.p[0]), 1); put(static_cast<uint64_t>(best.p[1]), 1);
    for (int n = 0; n < 16; ++n) put(static_cast<uint64_t>(idx[n]), n == 0 ? 3 : 4);
    std::memcpy(out, v, 16);
}
static Image Half(const Image& s) { // Mittel aus 2x2, Farben nach Deckung gewichtet, sonst dunkle Raender
    Image d{std::max(1, s.w / 2), std::max(1, s.h / 2), {}}; d.px.resize(static_cast<size_t>(d.w) * d.h * 4);
    for (int y = 0; y < d.h; ++y) for (int x = 0; x < d.w; ++x) {
        int sum[4] = {}, flat[3] = {};
        for (int j = 0; j < 2; ++j) for (int i = 0; i < 2; ++i) {
            const uint8_t* p = &s.px[(static_cast<size_t>(std::min(y * 2 + j, s.h - 1)) * s.w + std::min(x * 2 + i, s.w - 1)) * 4];
            for (int k = 0; k < 3; ++k) { sum[k] += p[k] * p[3]; flat[k] += p[k]; } sum[3] += p[3];
        }
        uint8_t* o = &d.px[(static_cast<size_t>(y) * d.w + x) * 4];
        for (int k = 0; k < 3; ++k) o[k] = static_cast<uint8_t>(sum[3] ? (sum[k] + sum[3] / 2) / sum[3] : (flat[k] + 2) / 4);
        o[3] = static_cast<uint8_t>((sum[3] + 2) / 4);
    }
    return d;
}
static bool Convert(const std::string& in, int w, int h, int most, const std::string& out) {
    Image im{w, h, std::vector<uint8_t>(static_cast<size_t>(w) * h * 4)};
    std::ifstream f(in, std::ios::binary); if (!f.read(reinterpret_cast<char*>(im.px.data()), static_cast<std::streamsize>(im.px.size()))) return false;
    int levels = 1; for (int s = std::max(w, h); s > 1; s /= 2) ++levels;
    if (most > 0) levels = std::min(levels, most);
    uint32_t head[37] = {0x20534444, 124, 0xA1007, static_cast<uint32_t>(h), static_cast<uint32_t>(w), static_cast<uint32_t>((w + 3) / 4 * ((h + 3) / 4) * 16), 0, static_cast<uint32_t>(levels)};
    head[19] = 32; head[20] = 4; head[21] = 0x30315844; head[27] = 0x401008; // DX10-Kopf
    head[32] = 98; head[33] = 3; head[35] = 1; // BC7_UNORM, 2D, ein Bild
    std::ofstream o(out + ".part", std::ios::binary); o.write(reinterpret_cast<char*>(head), sizeof head);
    for (int l = 0; l < levels; ++l) {
        std::vector<uint8_t> data(static_cast<size_t>((im.w + 3) / 4) * ((im.h + 3) / 4) * 16); size_t at = 0;
        for (int y = 0; y < im.h; y += 4) for (int x = 0; x < im.w; x += 4, at += 16) {
            uint8_t b[64];
            for (int j = 0; j < 4; ++j) for (int i = 0; i < 4; ++i)
                std::memcpy(b + (j * 4 + i) * 4, &im.px[(static_cast<size_t>(std::min(y + j, im.h - 1)) * im.w + std::min(x + i, im.w - 1)) * 4], 4);
            Block(b, &data[at]);
        }
        o.write(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
        if (l + 1 < levels) im = Half(im);
    }
    o.close(); return o && std::rename((out + ".part").c_str(), out.c_str()) == 0;
}
int main(int argc, char** argv) {
    if (argc != 2) { std::cerr << "bc7 AUFTRAEGE\n"; return 2; }
    struct Job { std::string in; int w, h, most; std::string out; }; std::vector<Job> jobs; Job j;
    // je Zeile, mit Tabulator getrennt: Rohdaten, Breite, Hoehe, hoechstens so viele Stufen (0 = alle), Ziel
    std::string w, h, most;
    for (std::ifstream f(argv[1]); std::getline(f, j.in, '\t') && std::getline(f, w, '\t') && std::getline(f, h, '\t') && std::getline(f, most, '\t') && std::getline(f, j.out);) {
        j.w = std::stoi(w); j.h = std::stoi(h); j.most = std::stoi(most); jobs.push_back(j);
    }
    std::atomic<size_t> next{0}; std::atomic<int> bad{0}; std::vector<std::thread> pool;
    for (int t = 0; t < 4; ++t) pool.emplace_back([&] {
        for (size_t i; (i = next++) < jobs.size();) if (!Convert(jobs[i].in, jobs[i].w, jobs[i].h, jobs[i].most, jobs[i].out)) { ++bad; std::cerr << "Fehler: " + jobs[i].out + "\n"; }
    });
    for (auto& t : pool) t.join();
    return bad ? 1 : 0;
}
