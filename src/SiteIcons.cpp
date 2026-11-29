#include "SiteIcons.h"

#include <algorithm>
#include <cstring>
#include <utility>

namespace BiscottiWeb {

namespace {

uint16_t le16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
uint32_t le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }

uint32_t premultiplied(uint32_t r, uint32_t g, uint32_t b, uint32_t a)
{
    return a << 24 | (r * a / 255) << 16 | (g * a / 255) << 8 | (b * a / 255);
}

// An ICO's directory: 6 bytes of header, then 16 a entry.
constexpr size_t kIcoHeader = 6;
constexpr size_t kIcoEntry = 16;

int entryWidth(const uint8_t* entry) { return entry[0] ? entry[0] : 256; }

} // namespace

std::string siteOf(const std::string& pageUrl)
{
    size_t scheme = pageUrl.find("://");
    if (scheme == std::string::npos)
        return { };
    std::string name = pageUrl.substr(0, scheme);
    if (name != "http" && name != "https")
        return { };
    size_t end = pageUrl.find_first_of("/?#", scheme + 3);
    std::string site = pageUrl.substr(0, end);
    // Credentials before the host stay out of it.
    size_t at = site.find('@', scheme + 3);
    if (at != std::string::npos)
        site = name + "://" + site.substr(at + 1);
    if (site.size() <= scheme + 3)
        return { };
    return site;
}

std::string faviconAddress(const std::string& pageUrl)
{
    std::string site = siteOf(pageUrl);
    return site.empty() ? site : site + "/favicon.ico";
}

bool isPng(const uint8_t* bytes, size_t size)
{
    static const uint8_t signature[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n' };
    return size >= 8 && !memcmp(bytes, signature, 8);
}

int pickIcoEntry(const uint8_t* bytes, size_t size, int want)
{
    if (size < kIcoHeader || le16(bytes) != 0 || le16(bytes + 2) != 1)
        return -1;
    int count = le16(bytes + 4);
    if (!count || size < kIcoHeader + kIcoEntry * count)
        return -1;
    int best = -1;
    int bestWidth = 0;
    for (int index = 0; index < count; ++index) {
        const uint8_t* entry = bytes + kIcoHeader + kIcoEntry * index;
        uint32_t length = le32(entry + 8);
        uint32_t offset = le32(entry + 12);
        if (!length || offset > size || length > size - offset)
            continue;
        int width = entryWidth(entry);
        bool better;
        if (best < 0)
            better = true;
        else if (bestWidth >= want)
            better = width >= want && width < bestWidth;
        else
            better = width > bestWidth;
        if (better) {
            best = index;
            bestWidth = width;
        }
    }
    return best;
}

bool decodeIcoEntry(const uint8_t* bytes, size_t size, int index, SiteIcon& icon, std::vector<uint8_t>& png)
{
    if (index < 0 || size < kIcoHeader + kIcoEntry * (index + 1))
        return false;
    const uint8_t* entry = bytes + kIcoHeader + kIcoEntry * index;
    uint32_t length = le32(entry + 8);
    uint32_t offset = le32(entry + 12);
    if (offset > size || length > size - offset)
        return false;
    const uint8_t* data = bytes + offset;
    if (isPng(data, length)) {
        png.assign(data, data + length);
        return true;
    }
    // A DIB: BITMAPINFOHEADER with the height doubled for the AND mask under the colors.
    if (length < 40 || le32(data) < 40)
        return false;
    int width = static_cast<int32_t>(le32(data + 4));
    int height = static_cast<int32_t>(le32(data + 8)) / 2;
    int bits = le16(data + 14);
    uint32_t compression = le32(data + 16);
    if (width <= 0 || height <= 0 || width > 256 || height > 256 || compression != 0)
        return false;
    if (bits != 32 && bits != 24 && bits != 8 && bits != 4 && bits != 1)
        return false;
    uint32_t colors = bits <= 8 ? (le32(data + 32) ? le32(data + 32) : 1u << bits) : 0;
    size_t header = le32(data);
    // colors * 4 has to stay in 32 bits, and the palette has to start inside the entry.
    if (colors > 256 || header > length)
        return false;
    size_t palette = header;
    size_t pixels = palette + colors * 4;
    size_t stride = (static_cast<size_t>(width) * bits + 31) / 32 * 4;
    size_t maskStride = (static_cast<size_t>(width) + 31) / 32 * 4;
    size_t mask = pixels + stride * height;
    // Some icons leave the mask off, which counts as all shown.
    bool hasMask = mask + maskStride * height <= length;
    if (mask > length)
        return false;
    icon.width = width;
    icon.height = height;
    icon.pixels.assign(static_cast<size_t>(width) * height, 0);
    bool anyAlpha = false;
    for (int y = 0; y < height; ++y) {
        // Rows go bottom up.
        const uint8_t* row = data + pixels + stride * (height - 1 - y);
        const uint8_t* maskRow = data + mask + maskStride * (height - 1 - y);
        for (int x = 0; x < width; ++x) {
            uint32_t r, g, b, a = 255;
            if (bits == 32) {
                b = row[x * 4];
                g = row[x * 4 + 1];
                r = row[x * 4 + 2];
                a = row[x * 4 + 3];
                anyAlpha |= a != 0;
            } else if (bits == 24) {
                b = row[x * 3];
                g = row[x * 3 + 1];
                r = row[x * 3 + 2];
            } else {
                int perByte = 8 / bits;
                int shift = 8 - bits - (x % perByte) * bits;
                uint32_t color = (row[x / perByte] >> shift) & ((1u << bits) - 1);
                if (color >= colors)
                    return false;
                const uint8_t* entry = data + palette + color * 4;
                b = entry[0];
                g = entry[1];
                r = entry[2];
            }
            if (hasMask && (maskRow[x / 8] >> (7 - x % 8) & 1))
                a = 0;
            icon.pixels[static_cast<size_t>(y) * width + x] = premultiplied(r, g, b, a);
        }
    }
    // A 32-bit icon with every alpha 0 means the alpha is unused, and the mask says what shows.
    if (bits == 32 && !anyAlpha) {
        for (int y = 0; y < height; ++y) {
            const uint8_t* row = data + pixels + stride * (height - 1 - y);
            const uint8_t* maskRow = data + mask + maskStride * (height - 1 - y);
            for (int x = 0; x < width; ++x) {
                bool hidden = hasMask && (maskRow[x / 8] >> (7 - x % 8) & 1);
                icon.pixels[static_cast<size_t>(y) * width + x] = premultiplied(row[x * 4 + 2], row[x * 4 + 1], row[x * 4], hidden ? 0 : 255);
            }
        }
    }
    return true;
}

bool decodeFavicon(const uint8_t* bytes, size_t size, int want, SiteIcon& icon)
{
    if (isPng(bytes, size))
        return decodePng(bytes, size, icon);
    int entry = pickIcoEntry(bytes, size, want);
    if (entry < 0)
        return false;
    std::vector<uint8_t> png;
    if (!decodeIcoEntry(bytes, size, entry, icon, png))
        return false;
    return png.empty() || decodePng(png.data(), png.size(), icon);
}

SiteIconFetcher::SiteIconFetcher(Fetch fetch)
    : m_fetch(std::move(fetch))
    , m_thread([this] { run(); })
{
}

SiteIconFetcher::~SiteIconFetcher()
{
    {
        std::lock_guard<std::mutex> locker(m_lock);
        m_quit = true;
    }
    m_wake.notify_all();
    m_thread.join();
}

bool SiteIconFetcher::want(const std::string& pageUrl)
{
    std::string site = siteOf(pageUrl);
    if (site.empty())
        return false;
    {
        std::lock_guard<std::mutex> locker(m_lock);
        if (!m_asked.insert(site).second)
            return false;
        m_queue.push_back(pageUrl);
    }
    m_wake.notify_one();
    return true;
}

std::vector<SiteIconFetcher::Result> SiteIconFetcher::done()
{
    std::lock_guard<std::mutex> locker(m_lock);
    return std::exchange(m_done, { });
}

void SiteIconFetcher::run()
{
    for (;;) {
        std::string pageUrl;
        {
            std::unique_lock<std::mutex> locker(m_lock);
            m_wake.wait(locker, [this] { return m_quit || !m_queue.empty(); });
            if (m_quit)
                return;
            pageUrl = std::move(m_queue.front());
            m_queue.pop_front();
        }
        Result result;
        result.pageUrl = pageUrl;
        std::vector<uint8_t> body;
        if (m_fetch(faviconAddress(pageUrl), body) && body.size() <= kMaxBytes) {
            result.bytes = body.size();
            result.ok = decodeFavicon(body.data(), body.size(), kWant, result.icon);
        }
        std::lock_guard<std::mutex> locker(m_lock);
        m_done.push_back(std::move(result));
    }
}

void shrinkIcon(const uint32_t* pixels, int width, int height, int most, SiteIcon& icon)
{
    int step = std::max(1, (std::max(width, height) + most - 1) / most);
    icon.width = std::max(1, width / step);
    icon.height = std::max(1, height / step);
    icon.pixels.assign(static_cast<size_t>(icon.width) * icon.height, 0);
    for (int y = 0; y < icon.height; ++y) {
        for (int x = 0; x < icon.width; ++x) {
            uint32_t sum[4] = { };
            uint32_t count = 0;
            for (int row = y * step; row < std::min(height, (y + 1) * step); ++row) {
                for (int column = x * step; column < std::min(width, (x + 1) * step); ++column) {
                    uint32_t pixel = pixels[static_cast<size_t>(row) * width + column];
                    for (int channel = 0; channel < 4; ++channel)
                        sum[channel] += (pixel >> (channel * 8)) & 0xff;
                    ++count;
                }
            }
            uint32_t out = 0;
            for (int channel = 0; channel < 4; ++channel)
                out |= (count ? sum[channel] / count : 0) << (channel * 8);
            icon.pixels[static_cast<size_t>(y) * icon.width + x] = out;
        }
    }
}

} // namespace BiscottiWeb
