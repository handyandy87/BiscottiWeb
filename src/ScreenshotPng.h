// A screenshot as a PNG: the frame's 0xRRGGBBAA words as 8-bit RGB, rows with no filter, in stored
// deflate blocks, so there's nothing to compress on the console and any viewer opens it.

#pragma once

#include <cstdint>
#include <string>

namespace BiscottiWeb {

inline uint32_t pngCrc(uint32_t crc, const unsigned char* data, size_t size)
{
    static uint32_t table[256];
    static bool made = false;
    if (!made) {
        for (uint32_t n = 0; n < 256; ++n) {
            uint32_t c = n;
            for (int k = 0; k < 8; ++k)
                c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1;
            table[n] = c;
        }
        made = true;
    }
    crc = ~crc;
    for (size_t index = 0; index < size; ++index)
        crc = table[(crc ^ data[index]) & 0xff] ^ (crc >> 8);
    return ~crc;
}

namespace screenshot_detail {

inline void put32(std::string& out, uint32_t value)
{
    for (int shift = 24; shift >= 0; shift -= 8)
        out += static_cast<char>((value >> shift) & 0xff);
}

inline void chunk(std::string& out, const char* type, const std::string& body)
{
    put32(out, static_cast<uint32_t>(body.size()));
    std::string typed = std::string(type, 4) + body;
    out += typed;
    put32(out, pngCrc(0, reinterpret_cast<const unsigned char*>(typed.data()), typed.size()));
}

} // namespace screenshot_detail

// The PNG for width x height words, a row after the row before it. Empty for a size under 1 or over 4096.
inline std::string encodePng(const uint32_t* pixels, int width, int height)
{
    using namespace screenshot_detail;
    if (!pixels || width < 1 || height < 1 || width > 4096 || height > 4096)
        return { };
    std::string raw;
    raw.reserve(static_cast<size_t>(height) * (1 + static_cast<size_t>(width) * 3));
    for (int y = 0; y < height; ++y) {
        raw += '\0';
        for (int x = 0; x < width; ++x) {
            uint32_t word = pixels[static_cast<size_t>(y) * width + x];
            raw += static_cast<char>(word >> 24);
            raw += static_cast<char>(word >> 16);
            raw += static_cast<char>(word >> 8);
        }
    }
    std::string zlib;
    zlib.reserve(raw.size() + raw.size() / 65535 * 5 + 16);
    zlib += '\x78';
    zlib += '\x01';
    uint32_t a = 1;
    uint32_t b = 0;
    for (unsigned char c : raw) {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    for (size_t at = 0; at < raw.size() || !at;) {
        size_t size = raw.size() - at < 65535 ? raw.size() - at : 65535;
        bool last = at + size >= raw.size();
        zlib += static_cast<char>(last ? 1 : 0);
        zlib += static_cast<char>(size & 0xff);
        zlib += static_cast<char>(size >> 8);
        zlib += static_cast<char>(~size & 0xff);
        zlib += static_cast<char>((~size >> 8) & 0xff);
        zlib.append(raw, at, size);
        at += size;
        if (last)
            break;
    }
    put32(zlib, (b << 16) | a);
    std::string head;
    put32(head, static_cast<uint32_t>(width));
    put32(head, static_cast<uint32_t>(height));
    head += '\x08';
    head += '\x02';
    head += std::string(3, '\0');
    std::string png("\x89PNG\r\n\x1a\n", 8);
    chunk(png, "IHDR", head);
    chunk(png, "IDAT", zlib);
    chunk(png, "IEND", "");
    return png;
}

// Where a screenshot goes under the folder for them: when it was taken in seconds, how many have
// gone this run, and which screen.
inline std::string screenshotName(long long seconds, int number, bool tv)
{
    return std::to_string(seconds) + "-" + std::to_string(number) + (tv ? "-tv.png" : "-gamepad.png");
}

} // namespace BiscottiWeb
