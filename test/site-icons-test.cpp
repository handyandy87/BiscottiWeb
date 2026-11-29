// Mac checks of SiteIcons.cpp: the favicon address, picking and decoding ICO entries, and the
// fetching thread. PNG decoding is libpng's, so here it only has to be reached.
#include "../src/SiteIcons.h"

#include <chrono>
#include <cstdio>
#include <thread>

using namespace BiscottiWeb;

static int failures;
static int pngCalls;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

namespace BiscottiWeb {
bool decodePng(const uint8_t*, size_t, SiteIcon& icon)
{
    ++pngCalls;
    icon.width = icon.height = 1;
    icon.pixels = { 0xff00ff00 };
    return true;
}
bool encodePng(const SiteIcon&, std::vector<uint8_t>&) { return false; }
}

static void put16(std::vector<uint8_t>& out, unsigned value)
{
    out.push_back(value & 0xff);
    out.push_back(value >> 8 & 0xff);
}

static void put32(std::vector<uint8_t>& out, unsigned value)
{
    put16(out, value & 0xffff);
    put16(out, value >> 16);
}

// One entry's DIB: a size x size icon of bits per pixel, every pixel color, with the mask hiding
// the top left pixel.
static std::vector<uint8_t> dib(int size, int bits, uint32_t color)
{
    std::vector<uint8_t> out;
    put32(out, 40);
    put32(out, size);
    put32(out, size * 2);
    put16(out, 1);
    put16(out, bits);
    for (int i = 0; i < 6; ++i)
        put32(out, 0);
    if (bits == 1) {
        put32(out, 0);
        put32(out, color & 0xffffff);
    }
    int stride = (size * bits + 31) / 32 * 4;
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < stride; ++x) {
            if (bits == 32)
                out.push_back(static_cast<uint8_t>(color >> (x % 4 == 3 ? 24 : (x % 4) * 8)));
            else if (bits == 1)
                out.push_back(0xff);
        }
    }
    int maskStride = (size + 31) / 32 * 4;
    for (int y = 0; y < size; ++y)
        for (int x = 0; x < maskStride; ++x)
            out.push_back(y == size - 1 && x == 0 ? 0x80 : 0);
    return out;
}

static std::vector<uint8_t> ico(const std::vector<std::pair<int, std::vector<uint8_t>>>& entries)
{
    std::vector<uint8_t> out;
    put16(out, 0);
    put16(out, 1);
    put16(out, entries.size());
    unsigned offset = 6 + 16 * entries.size();
    for (auto& [size, data] : entries) {
        out.push_back(size == 256 ? 0 : size);
        out.push_back(size == 256 ? 0 : size);
        out.push_back(0);
        out.push_back(0);
        put16(out, 1);
        put16(out, 32);
        put32(out, data.size());
        put32(out, offset);
        offset += data.size();
    }
    for (auto& entry : entries)
        out.insert(out.end(), entry.second.begin(), entry.second.end());
    return out;
}

static void addresses()
{
    CHECK(faviconAddress("https://www.google.com/search?q=x") == "https://www.google.com/favicon.ico");
    CHECK(faviconAddress("http://example.com:8080") == "http://example.com:8080/favicon.ico");
    CHECK(faviconAddress("https://user:pass@example.com/a") == "https://example.com/favicon.ico");
    CHECK(faviconAddress("data:text/html,hi").empty());
    CHECK(faviconAddress("file:///x").empty());
    CHECK(faviconAddress("https://").empty());
    CHECK(siteOf("https://a.com/x#y") == "https://a.com");
}

static void picking()
{
    auto file = ico({ { 16, dib(16, 32, 0xff112233) }, { 48, dib(48, 32, 0xff445566) }, { 32, dib(32, 32, 0xff778899) } });
    CHECK(pickIcoEntry(file.data(), file.size(), 32) == 2);
    CHECK(pickIcoEntry(file.data(), file.size(), 16) == 0);
    CHECK(pickIcoEntry(file.data(), file.size(), 64) == 1);
    CHECK(pickIcoEntry(file.data(), 10, 32) == -1);
    std::vector<uint8_t> notIco = { 1, 2, 3, 4, 5, 6, 7, 8 };
    CHECK(pickIcoEntry(notIco.data(), notIco.size(), 32) == -1);
}

static void decoding()
{
    auto file = ico({ { 16, dib(16, 32, 0x80ff0000) } });
    SiteIcon icon;
    CHECK(decodeFavicon(file.data(), file.size(), 32, icon));
    CHECK(icon.width == 16 && icon.height == 16);
    // Half see-through red, premultiplied; the mask's pixel is gone.
    CHECK(icon.pixels[1] == 0x80800000);
    CHECK((icon.pixels[0] >> 24) == 0);
    // Every alpha 0 means the mask alone says what shows.
    auto opaque = ico({ { 16, dib(16, 32, 0x0000ff00) } });
    CHECK(decodeFavicon(opaque.data(), opaque.size(), 32, icon));
    CHECK(icon.pixels[1] == 0xff00ff00);
    CHECK((icon.pixels[0] >> 24) == 0);
    // Two colors from the palette.
    auto mono = ico({ { 16, dib(16, 1, 0x0000ff) } });
    CHECK(decodeFavicon(mono.data(), mono.size(), 32, icon));
    CHECK(icon.pixels[5] == 0xff0000ff);
    // A PNG inside an ICO, and a bare PNG, go to decodePng.
    std::vector<uint8_t> png = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n', 0, 0, 0, 0 };
    auto wrapped = ico({ { 32, png } });
    pngCalls = 0;
    CHECK(decodeFavicon(wrapped.data(), wrapped.size(), 32, icon));
    CHECK(decodeFavicon(png.data(), png.size(), 32, icon));
    CHECK(pngCalls == 2);
    // Cut short, a DIB is refused, not read past its end.
    auto cut = ico({ { 16, dib(16, 32, 0xff000000) } });
    cut.resize(cut.size() - 600);
    CHECK(!decodeFavicon(cut.data(), cut.size(), 32, icon));
    // An 8-bit DIB claiming 0x40000000 colors, whose palette size wraps to 0 in 32 bits, is
    // refused, not read through pixel 255's palette entry.
    std::vector<uint8_t> wrap;
    put32(wrap, 40);
    put32(wrap, 1);
    put32(wrap, 2);
    put16(wrap, 1);
    put16(wrap, 8);
    for (int i = 0; i < 4; ++i)
        put32(wrap, 0);
    put32(wrap, 0x40000000);
    put32(wrap, 0);
    put32(wrap, 255);
    put32(wrap, 0);
    auto wrapped8 = ico({ { 1, wrap } });
    CHECK(!decodeFavicon(wrapped8.data(), wrapped8.size(), 32, icon));
}

static void fetching()
{
    auto file = ico({ { 16, dib(16, 32, 0xff112233) } });
    std::vector<std::string> fetched;
    {
        SiteIconFetcher fetcher([&](const std::string& url, std::vector<uint8_t>& body) {
            fetched.push_back(url);
            if (url.find("bad") != std::string::npos)
                return false;
            body = file;
            return true;
        });
        CHECK(fetcher.want("https://a.com/one"));
        CHECK(!fetcher.want("https://a.com/two"));
        CHECK(fetcher.want("https://bad.com/"));
        CHECK(!fetcher.want("about:blank"));
        std::vector<SiteIconFetcher::Result> results;
        for (int tries = 0; tries < 200 && results.size() < 2; ++tries) {
            for (auto& result : fetcher.done())
                results.push_back(std::move(result));
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        CHECK(results.size() == 2);
        CHECK(results.size() == 2 && results[0].ok && results[0].pageUrl == "https://a.com/one" && results[0].icon.width == 16);
        CHECK(results.size() == 2 && !results[1].ok);
    }
    CHECK(fetched.size() == 2 && fetched[0] == "https://a.com/favicon.ico");
}

// A page's big icon comes down to the most across, averaged, and a small one stays as it is.
static void shrinking()
{
    std::vector<uint32_t> big(1024 * 512, 0xff2040ffu);
    big[0] = 0xff000000u;
    SiteIcon icon;
    shrinkIcon(big.data(), 1024, 512, 128, icon);
    CHECK(icon.width == 128 && icon.height == 64 && icon.pixels.size() == 128u * 64);
    CHECK(icon.pixels[1] == 0xff2040ffu);
    // The corner block of 64 has one black pixel in it.
    CHECK(icon.pixels[0] != 0xff2040ffu && (icon.pixels[0] >> 24) == 0xff);
    std::vector<uint32_t> small(16 * 16, 0x80402010u);
    shrinkIcon(small.data(), 16, 16, 128, icon);
    CHECK(icon.width == 16 && icon.height == 16 && icon.pixels == small);
    std::vector<uint32_t> line(4000, 0xffffffffu);
    shrinkIcon(line.data(), 4000, 1, 128, icon);
    CHECK(icon.width <= 128 && icon.height == 1);
}

int main()
{
    shrinking();
    addresses();
    picking();
    decoding();
    fetching();
    if (failures) {
        std::printf("site-icons-test: %d failed\n", failures);
        return 1;
    }
    std::printf("site-icons-test: all passed\n");
    return 0;
}
