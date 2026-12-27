#pragma once

#include "isa/big_endian.h"
#include "u8_archive.h"

#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

// Reads the title logo from the user's own disc (files/opening.bnr, the Wii Menu channel banner),
// so no game picture ever has to ship with the runtime.
namespace DiscLogo {

struct Image {
    uint32_t width = 0;
    uint32_t height = 0;
    std::vector<uint8_t> rgba;
};

// "LZ77" + type 0x10 stream as used inside channel banners.
inline bool Decompress(const uint8_t* in, size_t size, std::vector<uint8_t>& out) {
    constexpr uint32_t kMaxSize = 16u << 20;
    if (size < 8 || BigEndian::Read32(in) != 0x4C5A3737u || in[4] != 0x10) return false;
    const uint32_t total = in[5] | in[6] << 8 | in[7] << 16;
    if (total == 0 || total > kMaxSize) return false;
    out.clear();
    out.reserve(total);
    for (size_t pos = 8; out.size() < total;) {
        if (pos >= size) return false;
        const uint8_t flags = in[pos++];
        for (int bit = 7; bit >= 0 && out.size() < total; --bit) {
            if ((flags >> bit & 1) == 0) {
                if (pos >= size) return false;
                out.push_back(in[pos++]);
                continue;
            }
            if (size - pos < 2) return false;
            const uint32_t word = in[pos] << 8 | in[pos + 1];
            pos += 2;
            const size_t distance = (word & 0xFFF) + 1;
            if (distance > out.size()) return false;
            for (uint32_t n = (word >> 12) + 3; n != 0 && out.size() < total; --n) out.push_back(out[out.size() - distance]);
        }
    }
    return true;
}

// First image of a TPL, format RGB5A3 only.
inline std::optional<Image> DecodeRgb5A3(const std::vector<uint8_t>& tpl) {
    const auto word = [&](uint64_t at) { return at + 4 <= tpl.size() ? BigEndian::Read32(tpl.data() + at) : 0u; };
    if (word(0) != 0x0020AF30u || word(4) == 0) return std::nullopt;
    const uint64_t header = word(word(8));
    const uint32_t size = word(header);
    Image image{size & 0xFFFF, size >> 16, {}};
    const uint64_t data = word(header + 8);
    if (header == 0 || word(header + 4) != 5 || image.width == 0 || image.height == 0 || image.width > 1024 || image.height > 1024)
        return std::nullopt;
    const uint32_t tilesX = (image.width + 3) / 4, tilesY = (image.height + 3) / 4;
    if (data + uint64_t{tilesX} * tilesY * 32 > tpl.size()) return std::nullopt;
    image.rgba.resize(size_t{image.width} * image.height * 4);
    for (uint32_t y = 0; y < image.height; ++y) {
        for (uint32_t x = 0; x < image.width; ++x) {
            const uint32_t texel = (y / 4 * tilesX + x / 4) * 16 + y % 4 * 4 + x % 4;
            const uint32_t v = BigEndian::Read16(tpl.data() + data + texel * 2);
            uint8_t* p = &image.rgba[(size_t{y} * image.width + x) * 4];
            if (v & 0x8000) {
                for (int c = 0; c < 3; ++c) p[c] = static_cast<uint8_t>((v >> (10 - 5 * c) & 31) * 255 / 31);
                p[3] = 255;
            } else {
                for (int c = 0; c < 3; ++c) p[c] = static_cast<uint8_t>((v >> (8 - 4 * c) & 15) * 17);
                p[3] = static_cast<uint8_t>((v >> 12 & 7) * 255 / 7);
            }
        }
    }
    return image;
}

// Uncompressed 24-bit BMP, the drawings in files/Layout/bmp.
inline std::optional<Image> FromBmp(const std::vector<uint8_t>& bmp) {
    const auto word = [&](size_t at) { return static_cast<uint32_t>(bmp[at] | bmp[at + 1] << 8 | bmp[at + 2] << 16 | uint32_t{bmp[at + 3]} << 24); };
    if (bmp.size() < 54 || bmp[0] != 'B' || bmp[1] != 'M' || (word(28) & 0xFFFF) != 24 || word(30) != 0) return std::nullopt;
    Image image{word(18), word(22), {}};
    if (image.width == 0 || image.height == 0 || image.width > 2048 || image.height > 2048) return std::nullopt;
    const size_t data = word(10), stride = (size_t{image.width} * 3 + 3) & ~size_t{3};
    if (data + stride * image.height > bmp.size()) return std::nullopt;
    image.rgba.reserve(size_t{image.width} * image.height * 4);
    for (uint32_t y = image.height; y-- > 0;) { // the last line comes first
        const uint8_t* p = bmp.data() + data + stride * y;
        for (uint32_t x = 0; x < image.width; ++x, p += 3) image.rgba.insert(image.rgba.end(), {p[2], p[1], p[0], 255});
    }
    return image;
}

inline std::optional<Image> FromBanner(const std::vector<uint8_t>& bnr, std::string_view name = "c_banner30.tpl") {
    constexpr size_t kArchive = 0x600, kImd5 = 0x20;
    if (bnr.size() <= kArchive) return std::nullopt;
    std::vector<uint8_t> banner, archive, tpl;
    if (!RuntimeU8::Extract({bnr.begin() + kArchive, bnr.end()}, "banner.bin", banner) || banner.size() <= kImd5 ||
        !Decompress(banner.data() + kImd5, banner.size() - kImd5, archive) || !RuntimeU8::Extract(archive, name, tpl))
        return std::nullopt;
    return DecodeRgb5A3(tpl);
}

} // namespace DiscLogo
