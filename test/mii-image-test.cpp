// MiiImage.cpp's checks on the Mac: TGA files written by Pillow, and ones made here for the cases
// Pillow doesn't write.

#include "../src/MiiImage.h"
#include "../src/MiiMotion.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

using namespace BiscottiWeb;

namespace {

int failures = 0;

void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what);
        ++failures;
    }
}

// Pillow 11's TGA writer, 7x5 RGBA, bottom row first: pixel x, y is (36x, 60y, 255 - 30x) with
// alpha 0 where x + y is a multiple of 3, except row 2, all (10, 20, 30, 128). Plain, then
// run-length, then the run-length one without alpha.
const std::vector<uint8_t> kRaw { 0x00, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0x05, 0x00, 0x20,
    0x08, 0xff, 0xf0, 0x00, 0xff, 0xe1, 0xf0, 0x24, 0xff, 0xc3, 0xf0, 0x48, 0x00, 0xa5, 0xf0, 0x6c, 0xff, 0x87, 0xf0, 0x90, 0xff, 0x69,
    0xf0, 0xb4, 0x00, 0x4b, 0xf0, 0xd8, 0xff, 0xff, 0xb4, 0x00, 0x00, 0xe1, 0xb4, 0x24, 0xff, 0xc3, 0xb4, 0x48, 0xff, 0xa5, 0xb4, 0x6c,
    0x00, 0x87, 0xb4, 0x90, 0xff, 0x69, 0xb4, 0xb4, 0xff, 0x4b, 0xb4, 0xd8, 0x00, 0x1e, 0x14, 0x0a, 0x80, 0x1e, 0x14, 0x0a, 0x80, 0x1e,
    0x14, 0x0a, 0x80, 0x1e, 0x14, 0x0a, 0x80, 0x1e, 0x14, 0x0a, 0x80, 0x1e, 0x14, 0x0a, 0x80, 0x1e, 0x14, 0x0a, 0x80, 0xff, 0x3c, 0x00,
    0xff, 0xe1, 0x3c, 0x24, 0xff, 0xc3, 0x3c, 0x48, 0x00, 0xa5, 0x3c, 0x6c, 0xff, 0x87, 0x3c, 0x90, 0xff, 0x69, 0x3c, 0xb4, 0x00, 0x4b,
    0x3c, 0xd8, 0xff, 0xff, 0x00, 0x00, 0x00, 0xe1, 0x00, 0x24, 0xff, 0xc3, 0x00, 0x48, 0xff, 0xa5, 0x00, 0x6c, 0x00, 0x87, 0x00, 0x90,
    0xff, 0x69, 0x00, 0xb4, 0xff, 0x4b, 0x00, 0xd8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x54, 0x52, 0x55, 0x45, 0x56,
    0x49, 0x53, 0x49, 0x4f, 0x4e, 0x2d, 0x58, 0x46, 0x49, 0x4c, 0x45, 0x2e, 0x00 };
const std::vector<uint8_t> kRuns { 0x00, 0x00, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0x05, 0x00, 0x20,
    0x08, 0x06, 0xff, 0xf0, 0x00, 0xff, 0xe1, 0xf0, 0x24, 0xff, 0xc3, 0xf0, 0x48, 0x00, 0xa5, 0xf0, 0x6c, 0xff, 0x87, 0xf0, 0x90, 0xff,
    0x69, 0xf0, 0xb4, 0x00, 0x4b, 0xf0, 0xd8, 0xff, 0x06, 0xff, 0xb4, 0x00, 0x00, 0xe1, 0xb4, 0x24, 0xff, 0xc3, 0xb4, 0x48, 0xff, 0xa5,
    0xb4, 0x6c, 0x00, 0x87, 0xb4, 0x90, 0xff, 0x69, 0xb4, 0xb4, 0xff, 0x4b, 0xb4, 0xd8, 0x00, 0x86, 0x1e, 0x14, 0x0a, 0x80, 0x06, 0xff,
    0x3c, 0x00, 0xff, 0xe1, 0x3c, 0x24, 0xff, 0xc3, 0x3c, 0x48, 0x00, 0xa5, 0x3c, 0x6c, 0xff, 0x87, 0x3c, 0x90, 0xff, 0x69, 0x3c, 0xb4,
    0x00, 0x4b, 0x3c, 0xd8, 0xff, 0x06, 0xff, 0x00, 0x00, 0x00, 0xe1, 0x00, 0x24, 0xff, 0xc3, 0x00, 0x48, 0xff, 0xa5, 0x00, 0x6c, 0x00,
    0x87, 0x00, 0x90, 0xff, 0x69, 0x00, 0xb4, 0xff, 0x4b, 0x00, 0xd8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x54, 0x52,
    0x55, 0x45, 0x56, 0x49, 0x53, 0x49, 0x4f, 0x4e, 0x2d, 0x58, 0x46, 0x49, 0x4c, 0x45, 0x2e, 0x00 };
const std::vector<uint8_t> kRunsRGB { 0x00, 0x00, 0x0a, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x07, 0x00, 0x05, 0x00,
    0x18, 0x00, 0x06, 0xff, 0xf0, 0x00, 0xe1, 0xf0, 0x24, 0xc3, 0xf0, 0x48, 0xa5, 0xf0, 0x6c, 0x87, 0xf0, 0x90, 0x69, 0xf0, 0xb4, 0x4b,
    0xf0, 0xd8, 0x06, 0xff, 0xb4, 0x00, 0xe1, 0xb4, 0x24, 0xc3, 0xb4, 0x48, 0xa5, 0xb4, 0x6c, 0x87, 0xb4, 0x90, 0x69, 0xb4, 0xb4, 0x4b,
    0xb4, 0xd8, 0x86, 0x1e, 0x14, 0x0a, 0x06, 0xff, 0x3c, 0x00, 0xe1, 0x3c, 0x24, 0xc3, 0x3c, 0x48, 0xa5, 0x3c, 0x6c, 0x87, 0x3c, 0x90,
    0x69, 0x3c, 0xb4, 0x4b, 0x3c, 0xd8, 0x06, 0xff, 0x00, 0x00, 0xe1, 0x00, 0x24, 0xc3, 0x00, 0x48, 0xa5, 0x00, 0x6c, 0x87, 0x00, 0x90,
    0x69, 0x00, 0xb4, 0x4b, 0x00, 0xd8, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x54, 0x52, 0x55, 0x45, 0x56, 0x49, 0x53, 0x49,
    0x4f, 0x4e, 0x2d, 0x58, 0x46, 0x49, 0x4c, 0x45, 0x2e, 0x00 };

bool samePattern(const MiiPixels& pixels, bool alpha)
{
    if (pixels.width != 7 || pixels.height != 5 || pixels.rgba.size() != 7 * 5 * 4)
        return false;
    for (int y = 0; y < 5; ++y) {
        for (int x = 0; x < 7; ++x) {
            const uint8_t* pixel = &pixels.rgba[(y * 7 + x) * 4];
            uint8_t want[4] = { static_cast<uint8_t>(36 * x), static_cast<uint8_t>(60 * y), static_cast<uint8_t>(255 - 30 * x),
                static_cast<uint8_t>((x + y) % 3 ? 255 : 0) };
            if (y == 2) {
                want[0] = 10;
                want[1] = 20;
                want[2] = 30;
                want[3] = 128;
            }
            if (!alpha)
                want[3] = 255;
            if (std::memcmp(pixel, want, 4))
                return false;
        }
    }
    return true;
}

std::vector<uint8_t> header(int type, int width, int height, int depth, int descriptor)
{
    std::vector<uint8_t> file(18, 0);
    file[2] = static_cast<uint8_t>(type);
    file[12] = static_cast<uint8_t>(width);
    file[13] = static_cast<uint8_t>(width >> 8);
    file[14] = static_cast<uint8_t>(height);
    file[15] = static_cast<uint8_t>(height >> 8);
    file[16] = static_cast<uint8_t>(depth);
    file[17] = static_cast<uint8_t>(descriptor);
    return file;
}

void testPillowFiles()
{
    MiiPixels pixels;
    check(decodeTga(kRaw.data(), kRaw.size(), pixels) && samePattern(pixels, true), "Pillow's plain 32-bit file");
    pixels = { };
    check(decodeTga(kRuns.data(), kRuns.size(), pixels) && samePattern(pixels, true), "Pillow's run-length 32-bit file");
    pixels = { };
    check(decodeTga(kRunsRGB.data(), kRunsRGB.size(), pixels) && samePattern(pixels, false), "Pillow's run-length 24-bit file");
    // Every cut of the run-length file short of its last pixel, 121 bytes of pixels in, fails rather
    // than reading past it.
    bool cutsFail = true;
    for (size_t size = 0; size < 18 + 121; ++size) {
        MiiPixels cut;
        cutsFail = cutsFail && !decodeTga(kRuns.data(), size, cut);
    }
    check(cutsFail, "a file cut short fails");
}

void testMadeFiles()
{
    // Top row first and right to left, 16 bits with the alpha bit: 2x2 of red, green, blue and clear.
    auto file = header(2, 2, 2, 16, 0x30 | 1);
    const uint16_t values[4] = { 0x8000 | 0x1f, 0x8000 | 0x1f << 5, 0x8000 | 0x1f << 10, 0x7fff };
    for (uint16_t value : values) {
        file.push_back(static_cast<uint8_t>(value));
        file.push_back(static_cast<uint8_t>(value >> 8));
    }
    MiiPixels pixels;
    bool ok = decodeTga(file.data(), file.size(), pixels);
    const uint8_t want[16] = { 0, 255, 0, 255, 0, 0, 255, 255, 255, 255, 255, 0, 255, 0, 0, 255 };
    check(ok && pixels.rgba.size() == 16 && !std::memcmp(pixels.rgba.data(), want, 16), "16-bit, top row first, right to left");

    // Gray with alpha, 16 bits, one run of 3.
    file = header(11, 3, 1, 16, 0x20 | 8);
    file.insert(file.end(), { 0x82, 0x40, 0x80 });
    pixels = { };
    ok = decodeTga(file.data(), file.size(), pixels);
    const uint8_t gray[12] = { 0x40, 0x40, 0x40, 0x80, 0x40, 0x40, 0x40, 0x80, 0x40, 0x40, 0x40, 0x80 };
    check(ok && pixels.rgba.size() == 12 && !std::memcmp(pixels.rgba.data(), gray, 12), "run-length gray with alpha");

    // 32 bits that say they have no alpha, with every alpha byte 0, come out opaque.
    file = header(2, 1, 1, 32, 0x20);
    file.insert(file.end(), { 1, 2, 3, 0 });
    pixels = { };
    ok = decodeTga(file.data(), file.size(), pixels);
    const uint8_t opaque[4] = { 3, 2, 1, 255 };
    check(ok && !std::memcmp(pixels.rgba.data(), opaque, 4), "32-bit with no alpha bits is opaque");

    // An ID and an unused color map are skipped.
    file = header(2, 1, 1, 24, 0x20);
    file[0] = 3;
    file[1] = 1;
    file[5] = 2;
    file[7] = 24;
    file.insert(file.end(), { 'm', 'i', 'i', 9, 9, 9, 9, 9, 9, 7, 8, 9 });
    pixels = { };
    ok = decodeTga(file.data(), file.size(), pixels);
    const uint8_t skipped[4] = { 9, 8, 7, 255 };
    check(ok && !std::memcmp(pixels.rgba.data(), skipped, 4), "ID and color map skipped");

    MiiPixels none;
    file = header(1, 1, 1, 8, 0);
    file.push_back(0);
    check(!decodeTga(file.data(), file.size(), none), "a color-mapped file fails");
    file = header(2, 0, 1, 32, 0);
    check(!decodeTga(file.data(), file.size(), none), "a file with no width fails");
    file = header(2, 2000, 1, 32, 0);
    file.resize(18 + 8000);
    check(!decodeTga(file.data(), file.size(), none), "a file too wide fails");
    check(!decodeTga(nullptr, 0, none), "no file fails");
}

void testShrink()
{
    // 4x2 to 2x1: the left box has one opaque red pixel and three clear black ones, so it comes out
    // red at a quarter alpha, not darkened; the right box is all opaque white and blue.
    MiiPixels from;
    from.width = 4;
    from.height = 2;
    from.rgba = { 255, 0, 0, 255, 0, 0, 0, 0, 255, 255, 255, 255, 0, 0, 255, 255, 0, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 255, 0, 0, 255,
        255 };
    MiiPixels out = shrinkPixels(from, 2, 1);
    const uint8_t want[8] = { 255, 0, 0, 64, 128, 128, 255, 255 };
    check(out.width == 2 && out.height == 1 && !std::memcmp(out.rgba.data(), want, 8), "shrink weighs by alpha");

    // 3 to 2 across: the middle pixel is split between both.
    from.width = 3;
    from.height = 1;
    from.rgba = { 0, 0, 0, 255, 90, 90, 90, 255, 180, 180, 180, 255 };
    out = shrinkPixels(from, 2, 1);
    check(out.rgba.size() == 8 && out.rgba[0] == 30 && out.rgba[4] == 150 && out.rgba[3] == 255 && out.rgba[7] == 255, "shrink by a part");

    out = shrinkPixels(from, 5, 1);
    check(out.width == 3 && out.rgba == from.rgba, "shrink never grows");
}

// The service's standard picture as its file is laid out, made here: 128x128, 32 bits, bottom row
// first, a disc of one color on clear gray. Shrunk to the book's 60 and bled, every clear pixel
// touching the disc takes the disc's color and none of the gray.
void testStandardPicture()
{
    auto file = header(2, 128, 128, 32, 8);
    for (int row = 0; row < 128; ++row) {
        int y = 127 - row;
        for (int x = 0; x < 128; ++x) {
            float dx = x + 0.5f - 64;
            float dy = y + 0.5f - 64;
            bool disc = dx * dx + dy * dy < 50 * 50;
            if (disc)
                file.insert(file.end(), { 100, 150, 200, 255 });
            else
                file.insert(file.end(), { 0x80, 0x80, 0x80, 0 });
        }
    }
    check(file.size() == 65554, "the standard picture's size");
    MiiPixels pixels;
    check(decodeTga(file.data(), file.size(), pixels) && pixels.width == 128, "the standard picture decodes");
    const uint8_t* top = &pixels.rgba[0];
    const uint8_t* middle = &pixels.rgba[(64 * 128 + 64) * 4];
    check(top[3] == 0 && middle[0] == 200 && middle[1] == 150 && middle[2] == 100 && middle[3] == 255, "top row first, BGRA");

    pixels = shrinkPixels(pixels, 60, 60);
    bleedEdges(pixels);
    int edges = 0;
    bool edgesRight = true;
    for (int y = 0; y < 60; ++y) {
        for (int x = 0; x < 60; ++x) {
            const uint8_t* pixel = &pixels.rgba[(y * 60 + x) * 4];
            bool touches = false;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    int nx = x + dx;
                    int ny = y + dy;
                    if (nx >= 0 && ny >= 0 && nx < 60 && ny < 60 && pixels.rgba[(ny * 60 + nx) * 4 + 3])
                        touches = true;
                }
            if (pixel[3] || !touches)
                continue;
            ++edges;
            edgesRight = edgesRight && pixel[0] == 200 && pixel[1] == 150 && pixel[2] == 100;
        }
    }
    check(edges > 0 && edgesRight, "clear pixels at the edge take the disc's color");
    bool partlyClear = true;
    for (int x = 0; x < 60; ++x) {
        const uint8_t* pixel = &pixels.rgba[(30 * 60 + x) * 4];
        if (pixel[3] && pixel[3] < 255)
            partlyClear = partlyClear && pixel[0] == 200 && pixel[1] == 150 && pixel[2] == 100;
    }
    check(partlyClear, "the disc's soft edge keeps its color, no gray in it");
}

} // namespace

static void testMotion()
{
    // Standing straight at the start of the loop and halfway through, leaning furthest a quarter in.
    auto start = miiPose(0, 0);
    check(std::fabs(start.angle) < 1e-4f && std::fabs(start.lift) < 1e-4f, "std::fabs(start.angle) < 1e-4f && std::fabs(start.lift) < 1e-4f");
    double frame = 1000.0 / 60;
    auto quarter = miiPose(40 * frame, 0);
    check(std::fabs(quarter.angle - kMiiSwayDegrees) < 1e-3f && std::fabs(quarter.lift - kMiiBob) < 1e-3f, "std::fabs(quarter.angle - kMiiSwayDegrees) < 1e-3f && std::fabs(quarter.lift - kMiiBob) < 1e-3f");
    auto half = miiPose(80 * frame, 0);
    check(std::fabs(half.angle) < 1e-3f, "std::fabs(half.angle) < 1e-3f");
    check(std::fabs(miiPose(120 * frame, 0).angle + kMiiSwayDegrees) < 1e-3f, "std::fabs(miiPose(120 * frame, 0).angle + kMiiSwayDegrees) < 1e-3f");
    // The loop comes round.
    check(std::fabs(miiPose(200 * frame, 0).angle - miiPose(40 * frame, 0).angle) < 1e-3f, "std::fabs(miiPose(200 * frame, 0).angle - miiPose(40 * frame, 0).angle) < 1e-3f");
    // The hop: top at 4 frames, gone after 8.
    double tapped = 1000 * frame;
    auto top = miiPose(tapped + 4 * frame, tapped);
    auto still = miiPose(tapped + 4 * frame, 0);
    check(std::fabs(top.lift - still.lift - kMiiHop) < 1e-3f, "std::fabs(top.lift - still.lift - kMiiHop) < 1e-3f");
    check(miiHopping(tapped + 7 * frame, tapped), "miiHopping(tapped + 7 * frame, tapped)");
    check(!miiHopping(tapped + 9 * frame, tapped), "!miiHopping(tapped + 9 * frame, tapped)");
    check(!miiHopping(tapped - 1, tapped), "!miiHopping(tapped - 1, tapped)");
    check(!miiHopping(tapped, 0), "!miiHopping(tapped, 0)");
}

int main()
{
    testMotion();
    testPillowFiles();
    testMadeFiles();
    testShrink();
    testStandardPicture();
    if (failures) {
        std::printf("%d failed\n", failures);
        return 1;
    }
    std::printf("mii-image-test: all passed\n");
    return 0;
}
