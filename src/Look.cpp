// Look.h's reading, its fallbacks and the globe's decoding.

#include "Look.h"

#include "CardFile.h"

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace BiscottiWeb {

namespace {

// Past this the SD card's copy of Skin.dat or UserCss.dat isn't read, as the loader caps its own.
constexpr size_t kMaxOverride = 4 << 20;

bool readOverride(const std::string& path, std::vector<uint8_t>& bytes)
{
    return Present::readFile(path, bytes, kMaxOverride);
}

std::string trimmed(const std::vector<uint8_t>& bytes)
{
    size_t begin = 0;
    size_t end = bytes.size();
    auto space = [](uint8_t c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (begin < end && space(bytes[begin]))
        ++begin;
    while (end > begin && space(bytes[end - 1]))
        --end;
    return std::string(bytes.begin() + begin, bytes.begin() + end);
}

uint32_t little16(const uint8_t* p)
{
    return p[0] | p[1] << 8;
}

uint32_t little32(const uint8_t* p)
{
    return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24;
}

// The element's place in a GX2 micro tile, 8 by 8 elements, for 32 and 64 bits an element.
uint32_t microTileIndex(uint32_t x, uint32_t y, uint32_t bits)
{
    uint32_t x0 = x & 1, x1 = x >> 1 & 1, x2 = x >> 2 & 1;
    uint32_t y0 = y & 1, y1 = y >> 1 & 1, y2 = y >> 2 & 1;
    if (bits == 64)
        return x0 | y0 << 1 | x1 << 2 | x2 << 3 | y1 << 4 | y2 << 5;
    return x0 | x1 << 1 | y0 << 2 | x2 << 3 | y1 << 4 | y2 << 5;
}

uint32_t premultiplied(uint32_t r, uint32_t g, uint32_t b, uint32_t a)
{
    return a << 24 | (r * a + 127) / 255 << 16 | (g * a + 127) / 255 << 8 | (b * a + 127) / 255;
}

void rgb565(uint32_t color, uint32_t rgb[3])
{
    rgb[0] = ((color >> 11 & 31) * 255 + 15) / 31;
    rgb[1] = ((color >> 5 & 63) * 255 + 31) / 63;
    rgb[2] = ((color & 31) * 255 + 15) / 31;
}

} // namespace

Present::AssetSource lookSource(const char* value, bool& known)
{
    known = true;
    if (value && !strcmp(value, "title"))
        return Present::AssetSource::Title;
    if (value && !strcmp(value, "packed"))
        return Present::AssetSource::Packed;
    known = !value || !*value || !strcmp(value, "auto");
    return Present::AssetSource::Auto;
}

const char* lookSourceName(Present::AssetSource source)
{
    switch (source) {
    case Present::AssetSource::Title:
        return "title";
    case Present::AssetSource::Packed:
        return "packed";
    case Present::AssetSource::Auto:
        break;
    }
    return "auto";
}

std::vector<std::string> textureLayouts(const std::vector<std::string>& textures)
{
    std::vector<std::string> layouts;
    for (const std::string& file : textures) {
        if (file.compare(0, 8, "layouts/"))
            continue;
        size_t slash = file.find('/', 8);
        if (slash != std::string::npos)
            layouts.push_back(file.substr(8, slash - 8));
    }
    std::sort(layouts.begin(), layouts.end());
    layouts.erase(std::unique(layouts.begin(), layouts.end()), layouts.end());
    return layouts;
}

Look::Look(Present::AssetFiles& title, Present::AssetFiles& packed)
    : m_assets(title, packed)
{
}

void Look::line(const char* format, ...)
{
    if (!m_log)
        return;
    char text[512];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    m_log(std::string("look: ") + text);
}

void Look::load(const LookRequest& request)
{
    m_log = request.log;
    static const char* const kSaying[] = { "the console's browser title only", "the packed folder only",
        "the console's browser title, then the packed folder for what it doesn't have" };
    line("BISCOTTI_WEB_NATIVE_ASSETS=%s, %s", lookSourceName(request.source), kSaying[static_cast<int>(request.source)]);
    Present::NativeAssetsConfig config;
    config.source = request.source;
    config.layouts = textureLayouts(request.textures);
    config.layouts.insert(config.layouts.end(), request.layouts.begin(), request.layouts.end());
    std::sort(config.layouts.begin(), config.layouts.end());
    config.layouts.erase(std::unique(config.layouts.begin(), config.layouts.end()), config.layouts.end());
    if (!request.layouts.empty())
        config.families |= Present::assetFamilyBit(Present::AssetFamily::Layout);
    config.sounds = request.sounds;
    // Biscotti Web draws the account's Mii picture, so no Mii models.
    config.miiFiles.clear();
    if (!request.fonts.empty()) {
        config.families |= Present::assetFamilyBit(Present::AssetFamily::Font);
        config.fontFiles = request.fonts;
    }
    if (!request.messagePacks.empty()) {
        config.families |= Present::assetFamilyBit(Present::AssetFamily::Message);
        config.messagePacks = request.messagePacks;
    }
    config.log = request.log;
    if (request.clock)
        config.clock = request.clock;
    m_assets.load(config);

    if (!request.textures.empty())
        checkTextures(request.textures);
    m_missingSounds = 0;
    for (const std::string& event : request.sounds)
        m_missingSounds += !sound(event);
    if (m_missingSounds)
        line("%u of %u sounds missing, those stay silent", static_cast<unsigned>(m_missingSounds), static_cast<unsigned>(request.sounds.size()));
    else
        line("all %u sounds", static_cast<unsigned>(request.sounds.size()));
    if (!m_assets.open("skin"))
        line("no Skin.dat, so the engine's own form controls and plain media controls");
    if (!m_assets.open("usercss"))
        line("no UserCss.dat, so no style sheet under the pages");
    if (!m_assets.open("error"))
        line("no error.html, so the built-in error page");
    if (!m_assets.open("favicon"))
        line("no bookmark globe, so a bookmark with no icon shows none");
    if (!m_assets.open("audioonly"))
        line("no speaker picture, so a video with no picture stays black");
}

void Look::checkTextures(const std::vector<std::string>& files)
{
    m_missingTextures = 0;
    std::string firstMissing;
    for (const std::string& file : files) {
        if (!texture(file)) {
            if (!m_missingTextures++)
                firstMissing = file;
        }
    }
    if (m_missingTextures)
        line("%u of %u textures missing, the first %s; their quads draw flat", static_cast<unsigned>(m_missingTextures),
            static_cast<unsigned>(files.size()), firstMissing.c_str());
    else
        line("all %u textures", static_cast<unsigned>(files.size()));
}

std::map<std::string, std::map<std::string, const std::vector<uint8_t>*>> Look::layoutFiles() const
{
    std::map<std::string, std::map<std::string, const std::vector<uint8_t>*>> out;
    for (const std::string& name : m_assets.names(Present::AssetFamily::Layout)) {
        size_t slash = name.find('/', 8);
        if (name.compare(0, 8, "layouts/") || slash == std::string::npos)
            continue;
        if (const Present::Asset* asset = m_assets.open(name))
            out[name.substr(8, slash - 8)][name.substr(slash + 1)] = &asset->bytes;
    }
    return out;
}

const Present::Asset* Look::texture(const std::string& file) const
{
    const Present::Asset* asset = m_assets.open(file);
    return asset && asset->family == Present::AssetFamily::Texture ? asset : nullptr;
}

const Present::Asset* Look::sound(const std::string& event) const
{
    const Present::Asset* asset = m_assets.open("sound/" + event);
    return asset && asset->rate && !asset->samples.empty() ? asset : nullptr;
}

std::vector<uint8_t> Look::skin(const std::string& folder, std::string& from) const
{
    std::vector<uint8_t> bytes;
    std::string copied = folder + "/Skin.dat";
    if (readOverride(copied, bytes)) {
        from = copied;
        return bytes;
    }
    const Present::Asset* asset = m_assets.open("skin");
    if (!asset) {
        from = "nowhere";
        return { };
    }
    from = asset->fromTitle ? "the title" : "the packed folder";
    return asset->bytes;
}

std::string Look::userCss(const std::string& folder, std::string& from) const
{
    std::vector<uint8_t> bytes;
    std::string copied = folder + "/UserCss.dat";
    std::string css;
    if (readOverride(copied, bytes)) {
        from = copied;
        css = trimmed(bytes);
    } else if (const Present::Asset* asset = m_assets.open("usercss")) {
        from = asset->fromTitle ? "the title" : "the packed folder";
        css = trimmed(asset->bytes);
    } else {
        from = "nowhere";
        return { };
    }
    if (css.compare(0, 5, "data:")) {
        from += ", not a data: URL";
        return { };
    }
    return css;
}

std::string Look::errorTemplate() const
{
    const Present::Asset* asset = m_assets.open("error");
    return asset ? std::string(asset->bytes.begin(), asset->bytes.end()) : std::string();
}

const Present::Asset* Look::favicon() const
{
    return m_assets.open("favicon");
}

const Present::Asset* Look::font(const std::string& name) const
{
    return m_assets.open(name);
}

const Present::Asset* Look::messagePack(const std::string& name) const
{
    return m_assets.open("message/" + name + "/surf.msbt");
}

const Present::Asset* Look::audioOnly() const
{
    return m_assets.open("audioonly");
}

bool bflimIcon(const uint8_t* bytes, size_t size, SiteIcon& icon)
{
    Present::BflimInfo info;
    if (!Present::readBflim(bytes, size, info) || info.width > 256 || info.height > 256 || info.compMap != 0x00010203)
        return false;
    bool bc1 = info.surfaceFormat == 0x31;
    if (!bc1 && info.surfaceFormat != 0x1a)
        return false;
    if (info.tileMode != 1 && info.tileMode != 2)
        return false;
    uint32_t bits = bc1 ? 64 : 32;
    uint32_t block = bc1 ? 4 : 1;
    uint32_t across = (info.width + block - 1) / block;
    uint32_t down = (info.height + block - 1) / block;
    uint32_t step = info.tileMode == 1 ? std::max(64u, 2048 / bits) : std::max(8u, 256 / bits);
    uint32_t pitch = (across + step - 1) / step * step;
    icon.width = static_cast<int>(info.width);
    icon.height = static_cast<int>(info.height);
    icon.pixels.assign(static_cast<size_t>(info.width) * info.height, 0);
    for (uint32_t y = 0; y < down; ++y) {
        for (uint32_t x = 0; x < across; ++x) {
            size_t at = info.tileMode == 1 ? (static_cast<size_t>(y) * pitch + x) * bits / 8
                                           : 64 * bits / 8 * ((x >> 3) + static_cast<size_t>(y >> 3) * (pitch >> 3)) + bits * microTileIndex(x, y, bits) / 8;
            if (at + bits / 8 > info.imageSize)
                return false;
            const uint8_t* element = bytes + at;
            if (!bc1) {
                icon.pixels[static_cast<size_t>(y) * info.width + x] = premultiplied(element[0], element[1], element[2], element[3]);
                continue;
            }
            uint32_t c0 = little16(element);
            uint32_t c1 = little16(element + 2);
            uint32_t indices = little32(element + 4);
            uint32_t ends[2][3];
            rgb565(c0, ends[0]);
            rgb565(c1, ends[1]);
            uint32_t palette[4];
            palette[0] = premultiplied(ends[0][0], ends[0][1], ends[0][2], 255);
            palette[1] = premultiplied(ends[1][0], ends[1][1], ends[1][2], 255);
            if (c0 > c1) {
                palette[2] = premultiplied((2 * ends[0][0] + ends[1][0]) / 3, (2 * ends[0][1] + ends[1][1]) / 3, (2 * ends[0][2] + ends[1][2]) / 3, 255);
                palette[3] = premultiplied((ends[0][0] + 2 * ends[1][0]) / 3, (ends[0][1] + 2 * ends[1][1]) / 3, (ends[0][2] + 2 * ends[1][2]) / 3, 255);
            } else {
                palette[2] = premultiplied((ends[0][0] + ends[1][0]) / 2, (ends[0][1] + ends[1][1]) / 2, (ends[0][2] + ends[1][2]) / 2, 255);
                palette[3] = 0;
            }
            for (uint32_t texel = 0; texel < 16; ++texel) {
                uint32_t px = x * 4 + texel % 4;
                uint32_t py = y * 4 + texel / 4;
                if (px < info.width && py < info.height)
                    icon.pixels[static_cast<size_t>(py) * info.width + px] = palette[indices >> (2 * texel) & 3];
            }
        }
    }
    return true;
}

} // namespace BiscottiWeb
