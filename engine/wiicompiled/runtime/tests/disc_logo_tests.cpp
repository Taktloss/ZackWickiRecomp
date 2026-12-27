#include "disc_logo.h"

#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>

namespace {
void Require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}
std::vector<uint8_t> Tpl(uint32_t w, uint32_t h, size_t bytes) {
    std::vector<uint8_t> t(0x40 + bytes);
    const auto put = [&](size_t at, uint32_t v) { for (int i = 0; i < 4; ++i) t[at + i] = static_cast<uint8_t>(v >> (24 - 8 * i)); };
    put(0, 0x0020AF30); put(4, 1); put(8, 0xC); put(0xC, 0x14); put(0x14, h << 16 | w); put(0x18, 5); put(0x1C, 0x40);
    return t;
}
} // namespace

int main(int argc, char** argv) try {
    std::vector<uint8_t> out;
    // 'a', then copy 5 from distance 1, then 'b'
    const std::vector<uint8_t> lz{'L', 'Z', '7', '7', 0x10, 7, 0, 0, 0x40, 'a', 0x20, 0x00, 'b'};
    Require(DiscLogo::Decompress(lz.data(), lz.size(), out) && std::string(out.begin(), out.end()) == "aaaaaab", "lz77");
    for (size_t n = 0; n < lz.size(); ++n) Require(!DiscLogo::Decompress(lz.data(), n, out), "truncated lz77 accepted");
    const std::vector<uint8_t> bad{'L', 'Z', '7', '7', 0x10, 7, 0, 0, 0x80, 0x20, 0x05};
    Require(!DiscLogo::Decompress(bad.data(), bad.size(), out), "distance before the start accepted");

    auto tpl = Tpl(5, 4, 64);
    tpl[0x40] = 0xFC;                    // (0,0) opaque red
    tpl[0x40 + 32] = 0x3F; tpl[0x40 + 33] = 0xFF; // (4,0), second tile: white, alpha 3/7
    const auto image = DiscLogo::DecodeRgb5A3(tpl);
    Require(image && image->width == 5 && image->height == 4, "size");
    Require(image->rgba[0] == 255 && image->rgba[1] == 0 && image->rgba[3] == 255, "opaque texel");
    Require(image->rgba[16] == 255 && image->rgba[18] == 255 && image->rgba[19] == 109, "translucent texel");
    for (size_t n = 0; n < tpl.size(); ++n)
        Require(!DiscLogo::DecodeRgb5A3({tpl.begin(), tpl.begin() + n}), "truncated tpl accepted");
    Require(!DiscLogo::FromBanner({}) && !DiscLogo::FromBanner(std::vector<uint8_t>(0x1000)), "empty banner accepted");
    // 1x2, 24 bits, the lower line first and each line filled up to 4 bytes
    std::vector<uint8_t> bmp(54 + 8);
    bmp[0] = 'B'; bmp[1] = 'M'; bmp[10] = 54; bmp[18] = 1; bmp[22] = 2; bmp[28] = 24;
    bmp[54] = 1; bmp[55] = 2; bmp[56] = 3; bmp[58] = 4; bmp[59] = 5; bmp[60] = 6;
    const auto drawing = DiscLogo::FromBmp(bmp);
    Require(drawing && drawing->rgba == std::vector<uint8_t>{6, 5, 4, 255, 3, 2, 1, 255}, "bmp");
    for (size_t n = 0; n < bmp.size(); ++n) Require(!DiscLogo::FromBmp({bmp.begin(), bmp.begin() + n}), "truncated bmp accepted");
    bmp[28] = 8;
    Require(!DiscLogo::FromBmp(bmp), "bmp with a palette accepted");
    if (argc > 1) {
        std::ifstream file(argv[1], std::ios::binary);
        const auto logo = DiscLogo::FromBanner({std::istreambuf_iterator<char>(file), {}});
        Require(logo.has_value(), "no logo in this banner");
        std::cout << logo->width << "x" << logo->height << "\n";
    }
    std::cout << "disc logo tests passed\n";
} catch (const std::exception& e) {
    std::cerr << e.what() << "\n";
    return 1;
}
