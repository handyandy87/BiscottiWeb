// Mac checks of ScreenshotPng.h: the PNG it writes is read back by a small decoder that checks the
// signature, every chunk's CRC, the zlib header, the stored blocks and the Adler sum, and gives the
// pixels back.
#include "../src/ScreenshotPng.h"

#include <cstdio>
#include <vector>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

static uint32_t get32(const std::string& s, size_t at)
{
    return (static_cast<unsigned char>(s[at]) << 24) | (static_cast<unsigned char>(s[at + 1]) << 16) | (static_cast<unsigned char>(s[at + 2]) << 8)
        | static_cast<unsigned char>(s[at + 3]);
}

// The rows' bytes, or empty when anything is off.
static std::string decode(const std::string& png, int width, int height)
{
    if (png.compare(0, 8, "\x89PNG\r\n\x1a\n", 8))
        return { };
    size_t at = 8;
    std::string idat;
    bool ihdr = false;
    bool iend = false;
    while (at + 12 <= png.size()) {
        uint32_t size = get32(png, at);
        std::string type = png.substr(at + 4, 4);
        if (at + 12 + size > png.size())
            return { };
        std::string body = png.substr(at + 8, size);
        if (get32(png, at + 8 + size) != pngCrc(0, reinterpret_cast<const unsigned char*>(png.data() + at + 4), size + 4))
            return { };
        if (type == "IHDR") {
            ihdr = size == 13 && get32(body, 0) == static_cast<uint32_t>(width) && get32(body, 4) == static_cast<uint32_t>(height) && body[8] == 8 && body[9] == 2;
        } else if (type == "IDAT")
            idat += body;
        else if (type == "IEND")
            iend = true;
        at += 12 + size;
    }
    if (!ihdr || !iend || at != png.size() || idat.size() < 6 || idat[0] != 0x78 || ((idat[0] << 8) | static_cast<unsigned char>(idat[1])) % 31)
        return { };
    std::string raw;
    size_t pos = 2;
    bool last = false;
    while (!last) {
        if (pos + 5 > idat.size() || (idat[pos] & 6))
            return { };
        last = idat[pos] & 1;
        size_t size = static_cast<unsigned char>(idat[pos + 1]) | (static_cast<unsigned char>(idat[pos + 2]) << 8);
        size_t inverse = static_cast<unsigned char>(idat[pos + 3]) | (static_cast<unsigned char>(idat[pos + 4]) << 8);
        if ((size ^ inverse) != 0xffff || pos + 5 + size + 4 > idat.size())
            return { };
        raw.append(idat, pos + 5, size);
        pos += 5 + size;
    }
    uint32_t a = 1;
    uint32_t b = 0;
    for (unsigned char c : raw) {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    if (pos + 4 != idat.size() || get32(idat, pos) != ((b << 16) | a))
        return { };
    return raw;
}

int main()
{
    // The CRC-32 of "123456789" is the usual check value.
    CHECK(pngCrc(0, reinterpret_cast<const unsigned char*>("123456789"), 9) == 0xcbf43926u);

    std::vector<uint32_t> small = { 0x112233ffu, 0x445566ffu, 0x778899ffu, 0xaabbccffu, 0xddeeff00u, 0x000000ffu };
    auto png = encodePng(small.data(), 3, 2);
    auto raw = decode(png, 3, 2);
    CHECK(raw.size() == 2 * (1 + 9));
    CHECK(raw == std::string("\0\x11\x22\x33\x44\x55\x66\x77\x88\x99\0\xaa\xbb\xcc\xdd\xee\xff\0\0\0", 20));

    // A picture past one stored block's 65535 bytes: 300 x 100 is 90,100 bytes of rows.
    std::vector<uint32_t> big(300 * 100);
    for (size_t index = 0; index < big.size(); ++index)
        big[index] = static_cast<uint32_t>(index * 2654435761u) | 0xff;
    png = encodePng(big.data(), 300, 100);
    raw = decode(png, 300, 100);
    CHECK(raw.size() == 100 * 901);
    bool same = raw.size() == 100 * 901;
    for (int y = 0; y < 100 && same; ++y)
        for (int x = 0; x < 300 && same; ++x) {
            uint32_t word = big[y * 300 + x];
            const char* at = raw.data() + y * 901 + 1 + x * 3;
            same = static_cast<unsigned char>(at[0]) == (word >> 24) && static_cast<unsigned char>(at[1]) == ((word >> 16) & 0xff)
                && static_cast<unsigned char>(at[2]) == ((word >> 8) & 0xff);
        }
    CHECK(same);

    // A bit flipped in a chunk breaks the check, and sizes that can't be a picture give nothing.
    png[40] ^= 1;
    CHECK(decode(png, 300, 100).empty());
    CHECK(encodePng(small.data(), 0, 2).empty() && encodePng(nullptr, 3, 2).empty() && encodePng(small.data(), 5000, 1).empty());

    CHECK(screenshotName(1790000000, 3, true) == "1790000000-3-tv.png");
    CHECK(screenshotName(1790000000, 4, false) == "1790000000-4-gamepad.png");

    if (!failures)
        std::printf("screenshot-test: ok\n");
    return failures ? 1 : 0;
}
