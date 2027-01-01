// Site icons for bookmarks that have none kept: each site's /favicon.ico fetched once on a thread
// of its own, decoded to 32-bit premultiplied ARGB, and handed to the session to keep next to the
// book. The parsing here is plain C++ so the Mac can test it; PNG goes through libpng.

#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <functional>
#include <mutex>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace BiscottiWeb {

// 32-bit premultiplied ARGB in native byte order, width * 4 bytes a row, as the engine hands icons.
struct SiteIcon {
    std::vector<uint32_t> pixels;
    int width { 0 };
    int height { 0 };
};

// Where a page's site keeps its icon by convention: its scheme, host and port with /favicon.ico.
// Empty for anything but http and https.
std::string faviconAddress(const std::string& pageUrl);

// The site part of an address, scheme to port, which bookmarks on one site share.
std::string siteOf(const std::string& pageUrl);

// Which image of an ICO directory to take: the smallest at least want pixels across, or the
// biggest if none is. -1 when bytes isn't an ICO with a usable entry.
int pickIcoEntry(const uint8_t* bytes, size_t size, int want);

// Decodes an ICO's entry, a DIB of 32, 24, 8, 4 or 1 bits with its AND mask, or a PNG left in png
// for decodePng. False when it's neither.
bool decodeIcoEntry(const uint8_t* bytes, size_t size, int entry, SiteIcon&, std::vector<uint8_t>& png);

// Whether bytes start with PNG's signature.
bool isPng(const uint8_t* bytes, size_t size);

// A whole favicon file, an ICO or a PNG, to the image nearest want pixels across.
bool decodeFavicon(const uint8_t* bytes, size_t size, int want, SiteIcon&);

// A page's icon at most most pixels across, each pixel the average of the block it stands for. One
// that fits is copied as it is.
void shrinkIcon(const uint32_t* pixels, int width, int height, int most, SiteIcon&);

// Straight color channels and an alpha, 0 to 255 each, as one of a SiteIcon's pixels, cut down rather
// than rounded.
inline uint32_t iconPixel(uint32_t r, uint32_t g, uint32_t b, uint32_t a)
{
    return a << 24 | (r * a / 255) << 16 | (g * a / 255) << 8 | (b * a / 255);
}

// PNG to premultiplied ARGB, and straight RGBA back to PNG for a data: address. In SiteIconPng.cpp.
bool decodePng(const uint8_t* bytes, size_t size, SiteIcon&);
bool encodePng(const SiteIcon&, std::vector<uint8_t>& png);

// The fetching thread. want() queues a page's site once a run; the thread fetches with fetch,
// which returns false on any failure, and done() hands back what came of it on the session's
// thread.
class SiteIconFetcher {
public:
    using Fetch = std::function<bool(const std::string& url, std::vector<uint8_t>& body)>;
    struct Result {
        std::string pageUrl;
        bool ok { false };
        SiteIcon icon;
        size_t bytes { 0 };
    };

    explicit SiteIconFetcher(Fetch);
    ~SiteIconFetcher();

    // False when the site was asked for already this run.
    bool want(const std::string& pageUrl);
    // What's finished since the last call.
    std::vector<Result> done();

    // Icons bigger than this many bytes on the wire are dropped.
    static constexpr size_t kMaxBytes = 64 * 1024;
    // How big an icon is asked for, the book's favicon pane drawn at twice its size.
    static constexpr int kWant = 32;

private:
    void run();

    Fetch m_fetch;
    std::mutex m_lock;
    std::condition_variable m_wake;
    std::deque<std::string> m_queue;
    std::set<std::string> m_asked;
    std::vector<Result> m_done;
    bool m_quit { false };
    std::thread m_thread;
};

} // namespace BiscottiWeb
