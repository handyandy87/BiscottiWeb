// SiteIcons.h's PNG half, over libpng's simplified API.
#include "SiteIcons.h"

#include <png.h>

#include <algorithm>

namespace BiscottiWeb {

bool decodePng(const uint8_t* bytes, size_t size, SiteIcon& icon)
{
    png_image image { };
    image.version = PNG_IMAGE_VERSION;
    if (!png_image_begin_read_from_memory(&image, bytes, size))
        return false;
    // Anything past 256 across is no icon, and too big to hold.
    if (image.width > 256 || image.height > 256) {
        png_image_free(&image);
        return false;
    }
    image.format = PNG_FORMAT_RGBA;
    std::vector<uint8_t> rgba(PNG_IMAGE_SIZE(image));
    if (!png_image_finish_read(&image, nullptr, rgba.data(), 0, nullptr))
        return false;
    icon.width = static_cast<int>(image.width);
    icon.height = static_cast<int>(image.height);
    icon.pixels.resize(static_cast<size_t>(icon.width) * icon.height);
    for (size_t index = 0; index < icon.pixels.size(); ++index) {
        const uint8_t* p = &rgba[index * 4];
        uint32_t a = p[3];
        icon.pixels[index] = a << 24 | (p[0] * a / 255) << 16 | (p[1] * a / 255) << 8 | (p[2] * a / 255);
    }
    return true;
}

bool encodePng(const SiteIcon& icon, std::vector<uint8_t>& png)
{
    if (icon.width <= 0 || icon.height <= 0 || icon.pixels.size() != static_cast<size_t>(icon.width) * icon.height)
        return false;
    std::vector<uint8_t> rgba(icon.pixels.size() * 4);
    for (size_t index = 0; index < icon.pixels.size(); ++index) {
        uint32_t pixel = icon.pixels[index];
        uint32_t a = pixel >> 24;
        auto straight = [&](int shift) { return a ? static_cast<uint8_t>(std::min<uint32_t>(255, ((pixel >> shift) & 0xff) * 255 / a)) : 0; };
        rgba[index * 4] = straight(16);
        rgba[index * 4 + 1] = straight(8);
        rgba[index * 4 + 2] = straight(0);
        rgba[index * 4 + 3] = static_cast<uint8_t>(a);
    }
    png_image image { };
    image.version = PNG_IMAGE_VERSION;
    image.width = static_cast<png_uint_32>(icon.width);
    image.height = static_cast<png_uint_32>(icon.height);
    image.format = PNG_FORMAT_RGBA;
    png_alloc_size_t size = 0;
    if (!png_image_write_to_memory(&image, nullptr, &size, 0, rgba.data(), 0, nullptr))
        return false;
    png.resize(size);
    if (!png_image_write_to_memory(&image, png.data(), &size, 0, rgba.data(), 0, nullptr))
        return false;
    png.resize(size);
    return true;
}

} // namespace BiscottiWeb
