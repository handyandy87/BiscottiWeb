// MiiImage.h's TGA reader and shrink.

#include "MiiImage.h"

#include <algorithm>

namespace BiscottiWeb {

namespace {

constexpr int kMaxSide = 1024;

uint16_t little16(const uint8_t* at)
{
    return static_cast<uint16_t>(at[0] | at[1] << 8);
}

// One pixel of bytes bytes in the file's order into straight RGBA.
void toRGBA(const uint8_t* in, int bytes, bool gray, bool alphaBit, uint8_t* out)
{
    if (gray) {
        out[0] = out[1] = out[2] = in[0];
        out[3] = bytes == 2 ? in[1] : 255;
        return;
    }
    switch (bytes) {
    case 2: {
        // A RRRRRGG GGGBBBBB, little-endian, the top bit the alpha when the file says it has one.
        uint16_t value = little16(in);
        auto grow = [](int five) { return static_cast<uint8_t>(five << 3 | five >> 2); };
        out[0] = grow(value >> 10 & 0x1f);
        out[1] = grow(value >> 5 & 0x1f);
        out[2] = grow(value & 0x1f);
        out[3] = !alphaBit || value & 0x8000 ? 255 : 0;
        break;
    }
    case 3:
    case 4:
        out[0] = in[2];
        out[1] = in[1];
        out[2] = in[0];
        out[3] = bytes == 4 ? in[3] : 255;
        break;
    }
}

} // namespace

bool decodeTga(const uint8_t* data, size_t size, MiiPixels& pixels)
{
    constexpr size_t kHeader = 18;
    if (!data || size < kHeader)
        return false;
    int idLength = data[0];
    int mapType = data[1];
    int type = data[2];
    int mapLength = little16(data + 5);
    int mapEntryBits = data[7];
    int width = little16(data + 12);
    int height = little16(data + 14);
    int depth = data[16];
    int descriptor = data[17];
    bool gray = type == 3 || type == 11;
    bool runs = type == 10 || type == 11;
    if ((type != 2 && type != 3 && type != 10 && type != 11) || mapType > 1)
        return false;
    if (width <= 0 || height <= 0 || width > kMaxSide || height > kMaxSide)
        return false;
    if (gray ? depth != 8 && depth != 16 : depth != 15 && depth != 16 && depth != 24 && depth != 32)
        return false;
    int bytes = (depth + 7) / 8;
    int alphaBits = descriptor & 0x0f;
    bool rightToLeft = descriptor & 0x10;
    bool topDown = descriptor & 0x20;
    size_t at = kHeader + idLength + (mapType ? static_cast<size_t>(mapLength) * ((mapEntryBits + 7) / 8) : 0);
    if (at > size)
        return false;

    size_t count = static_cast<size_t>(width) * height;
    std::vector<uint8_t> file(count * 4);
    size_t done = 0;
    while (done < count) {
        size_t run = 1;
        bool repeat = false;
        if (runs) {
            if (at >= size)
                return false;
            uint8_t packet = data[at++];
            run = (packet & 0x7f) + 1;
            repeat = packet & 0x80;
        }
        run = std::min(run, count - done);
        for (size_t index = 0; index < run; ++index) {
            if (!repeat || index == 0) {
                if (at + bytes > size)
                    return false;
                toRGBA(data + at, bytes, gray, alphaBits > 0, &file[(done + index) * 4]);
                at += bytes;
            } else
                std::copy_n(&file[done * 4], 4, &file[(done + index) * 4]);
        }
        done += run;
    }

    // A 32-bit file that says it has no alpha, and whose alpha bytes are all 0, is opaque.
    if (depth == 32 && !alphaBits) {
        bool clear = true;
        for (size_t index = 0; index < count && clear; ++index)
            clear = !file[index * 4 + 3];
        if (clear) {
            for (size_t index = 0; index < count; ++index)
                file[index * 4 + 3] = 255;
        }
    }

    pixels.width = width;
    pixels.height = height;
    pixels.rgba.assign(count * 4, 0);
    for (int y = 0; y < height; ++y) {
        int fromY = topDown ? y : height - 1 - y;
        for (int x = 0; x < width; ++x) {
            int fromX = rightToLeft ? width - 1 - x : x;
            std::copy_n(&file[(static_cast<size_t>(fromY) * width + fromX) * 4], 4, &pixels.rgba[(static_cast<size_t>(y) * width + x) * 4]);
        }
    }
    return true;
}

MiiPixels shrinkPixels(const MiiPixels& from, int width, int height)
{
    width = std::min(width, from.width);
    height = std::min(height, from.height);
    if (width <= 0 || height <= 0 || (width == from.width && height == from.height))
        return from;
    MiiPixels out;
    out.width = width;
    out.height = height;
    out.rgba.assign(static_cast<size_t>(width) * height * 4, 0);
    // Each output pixel covers a box of the source, with the pixels on its edges weighed by how much
    // of them it covers.
    double scaleX = static_cast<double>(from.width) / width;
    double scaleY = static_cast<double>(from.height) / height;
    for (int y = 0; y < height; ++y) {
        double top = y * scaleY;
        double bottom = top + scaleY;
        for (int x = 0; x < width; ++x) {
            double left = x * scaleX;
            double right = left + scaleX;
            double sum[4] = { };
            double area = 0;
            for (int sy = static_cast<int>(top); sy < bottom && sy < from.height; ++sy) {
                double coverY = std::min<double>(sy + 1, bottom) - std::max<double>(sy, top);
                for (int sx = static_cast<int>(left); sx < right && sx < from.width; ++sx) {
                    double cover = coverY * (std::min<double>(sx + 1, right) - std::max<double>(sx, left));
                    const uint8_t* pixel = &from.rgba[(static_cast<size_t>(sy) * from.width + sx) * 4];
                    double alpha = pixel[3] * cover;
                    sum[0] += pixel[0] * alpha;
                    sum[1] += pixel[1] * alpha;
                    sum[2] += pixel[2] * alpha;
                    sum[3] += alpha;
                    area += cover;
                }
            }
            uint8_t* pixel = &out.rgba[(static_cast<size_t>(y) * width + x) * 4];
            if (sum[3] > 0) {
                for (int channel = 0; channel < 3; ++channel)
                    pixel[channel] = static_cast<uint8_t>(std::min(255.0, sum[channel] / sum[3] + 0.5));
            }
            pixel[3] = static_cast<uint8_t>(std::min(255.0, area > 0 ? sum[3] / area + 0.5 : 0));
        }
    }
    return out;
}

void bleedEdges(MiiPixels& pixels)
{
    const MiiPixels from = pixels;
    for (int y = 0; y < pixels.height; ++y) {
        for (int x = 0; x < pixels.width; ++x) {
            uint8_t* pixel = &pixels.rgba[(static_cast<size_t>(y) * pixels.width + x) * 4];
            if (pixel[3])
                continue;
            unsigned sum[3] = { };
            unsigned weight = 0;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    int nx = x + dx;
                    int ny = y + dy;
                    if (nx < 0 || ny < 0 || nx >= from.width || ny >= from.height)
                        continue;
                    const uint8_t* next = &from.rgba[(static_cast<size_t>(ny) * from.width + nx) * 4];
                    for (int channel = 0; channel < 3; ++channel)
                        sum[channel] += next[channel] * next[3];
                    weight += next[3];
                }
            }
            if (!weight)
                continue;
            for (int channel = 0; channel < 3; ++channel)
                pixel[channel] = static_cast<uint8_t>((sum[channel] + weight / 2) / weight);
        }
    }
}

} // namespace BiscottiWeb
