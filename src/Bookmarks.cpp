// Bookmarks.h's files. The book is a first line naming the format, then a line for each bookmark
// with its slot, address and title between tabs. Backslashes, tabs and line breaks in them are
// written as \\, \t and \n. An icon is icons/<a hash of its address>.icon: "BIC1", the width and
// height in two bytes each, then the pixels, all big-endian.

#include "Bookmarks.h"

#include "CardFile.h"
#include "Stock.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <functional>
#include <memory>
#include <sys/stat.h>
#include <utility>
#include <wiiucompat.h>

namespace BiscottiWeb {

namespace {

const char* const kFormat = "Biscotti Web bookmarks 1";

std::string escape(const std::string& text)
{
    std::string out;
    for (char character : text) {
        switch (character) {
        case '\\':
            out += "\\\\";
            break;
        case '\t':
            out += "\\t";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            break;
        default:
            out += character;
        }
    }
    return out;
}

std::string unescape(const std::string& text)
{
    std::string out;
    for (size_t at = 0; at < text.size(); ++at) {
        if (text[at] != '\\' || at + 1 == text.size()) {
            out += text[at];
            continue;
        }
        char next = text[++at];
        out += next == 't' ? '\t' : next == 'n' ? '\n' : next;
    }
    return out;
}

// Runs work on the SD card writer, after everything handed to it before.
void onWriter(std::function<void()> work)
{
    wiiu_writer_call([](void* context) {
        std::unique_ptr<std::function<void()>> job(static_cast<std::function<void()>*>(context));
        (*job)();
    }, new std::function<void()>(std::move(work)));
}

// Hands contents to the SD card writer, which saves it through path.new, so a save that gets cut
// off leaves the old file whole.
bool writeFile(const std::string& path, const std::string& contents)
{
    wiiu_writer_save(path.c_str(), contents.data(), contents.size());
    return true;
}

// FNV-1a, 64 bits, for a file name that any address fits in.
std::string hashName(const std::string& text)
{
    uint64_t hash = 0xcbf29ce484222325ull;
    for (unsigned char character : text) {
        hash ^= character;
        hash *= 0x100000001b3ull;
    }
    char name[24];
    snprintf(name, sizeof(name), "%016llx", static_cast<unsigned long long>(hash));
    return name;
}

} // namespace

Bookmarks::Bookmarks(std::string folder)
    : m_folder(std::move(folder))
{
}

std::string Bookmarks::bookPath() const
{
    return m_folder + "/bookmarks.txt";
}

std::string Bookmarks::iconPath(const std::string& url) const
{
    return m_folder + "/icons/" + hashName(url) + ".icon";
}

bool Bookmarks::load()
{
    m_slots = { };
    // A save that got cut off left bookmarks.txt.new.
    wiiu_recover_file(bookPath().c_str());
    std::string text;
    if (!Present::readFile(bookPath(), text, SIZE_MAX))
        return false;
    size_t at = 0;
    bool first = true;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos)
            end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        if (first) {
            first = false;
            if (line != kFormat)
                return false;
            continue;
        }
        if (line.rfind("long\t", 0) == 0) {
            m_longOpenedAt = strtoll(line.c_str() + 5, nullptr, 10);
            continue;
        }
        if (line == "curtain\t1") {
            m_curtain = true;
            continue;
        }
        if (line.rfind("spread\t", 0) == 0) {
            m_spread = static_cast<int>(strtol(line.c_str() + 7, nullptr, 10));
            continue;
        }
        // "visit", the slot, its score and its last visit, after the slot's own line. Builds before
        // these lines skip them.
        if (line.rfind("visit\t", 0) == 0) {
            long slot = -1;
            unsigned long score = 0;
            long long lastVisit = 0;
            if (sscanf(line.c_str() + 6, "%ld\t%lu\t%lld", &slot, &score, &lastVisit) == 3 && slot >= 0 && slot < kBookmarkSlots && m_slots[slot]) {
                m_slots[slot]->score = static_cast<uint32_t>(score);
                m_slots[slot]->lastVisit = lastVisit;
            }
            continue;
        }
        size_t urlStart = line.find('\t');
        size_t titleStart = urlStart == std::string::npos ? std::string::npos : line.find('\t', urlStart + 1);
        if (titleStart == std::string::npos)
            continue;
        char* numberEnd = nullptr;
        long slot = strtol(line.c_str(), &numberEnd, 10);
        if (numberEnd != line.c_str() + urlStart || slot < 0 || slot >= kBookmarkSlots || m_slots[slot])
            continue;
        m_slots[slot] = Bookmark { unescape(line.substr(titleStart + 1)), unescape(line.substr(urlStart + 1, titleStart - urlStart - 1)) };
    }
    return true;
}

bool Bookmarks::save() const
{
    std::string contents = std::string(kFormat) + "\n";
    for (int slot = 0; slot < kBookmarkSlots; ++slot) {
        if (m_slots[slot])
            contents += std::to_string(slot) + "\t" + escape(m_slots[slot]->url) + "\t" + escape(m_slots[slot]->title) + "\n";
    }
    for (int slot = 0; slot < kBookmarkSlots; ++slot) {
        if (m_slots[slot] && m_slots[slot]->lastVisit)
            contents += "visit\t" + std::to_string(slot) + "\t" + std::to_string(m_slots[slot]->score) + "\t" + std::to_string(m_slots[slot]->lastVisit) + "\n";
    }
    if (m_longOpenedAt)
        contents += "long\t" + std::to_string(m_longOpenedAt) + "\n";
    if (m_spread)
        contents += "spread\t" + std::to_string(m_spread) + "\n";
    if (m_curtain)
        contents += "curtain\t1\n";
    uint32_t save = m_saves->fetch_add(1) + 1;
    onWriter([folder = m_folder, path = bookPath(), contents = std::move(contents), save, saves = m_saves, failed = m_saveFailed] {
        if (saves->load() != save)
            return;
        mkdir(folder.c_str(), 0777);
        if (wiiu_save_file(path.c_str(), contents.data(), contents.size()) && wiiu_save_file(path.c_str(), contents.data(), contents.size()))
            failed->store(true);
    });
    return true;
}

int Bookmarks::count() const
{
    int count = 0;
    for (auto& slot : m_slots) {
        if (slot)
            ++count;
    }
    return count;
}

int Bookmarks::find(const std::string& url) const
{
    for (int slot = 0; slot < kBookmarkSlots; ++slot) {
        if (m_slots[slot] && m_slots[slot]->url == url)
            return slot;
    }
    return -1;
}

int Bookmarks::add(Bookmark bookmark)
{
    for (int slot = 0; slot < kBookmarkSlots; ++slot) {
        if (!m_slots[slot]) {
            m_slots[slot] = std::move(bookmark);
            return slot;
        }
    }
    return -1;
}

void Bookmarks::visit(int slot, int64_t now)
{
    if (slot >= 0 && slot < kBookmarkSlots && m_slots[slot])
        BiscottiWeb::visit(m_slots[slot]->score, m_slots[slot]->lastVisit, now);
}

void Bookmarks::update(int slot, Bookmark bookmark)
{
    if (slot < 0 || slot >= kBookmarkSlots || !m_slots[slot])
        return;
    bookmark.score = m_slots[slot]->score;
    bookmark.lastVisit = m_slots[slot]->lastVisit;
    std::string oldURL = std::exchange(m_slots[slot], std::move(bookmark))->url;
    if (oldURL == m_slots[slot]->url || find(oldURL) >= 0)
        return;
    onWriter([from = iconPath(oldURL), to = iconPath(m_slots[slot]->url)] {
        struct stat info;
        if (stat(to.c_str(), &info))
            ::rename(from.c_str(), to.c_str());
        else
            ::remove(from.c_str());
    });
}

void Bookmarks::remove(int slot)
{
    if (slot < 0 || slot >= kBookmarkSlots || !m_slots[slot])
        return;
    std::string url = std::move(m_slots[slot]->url);
    m_slots[slot].reset();
    if (find(url) < 0)
        wiiu_writer_remove(iconPath(url).c_str());
}

bool Bookmarks::move(int from, int to)
{
    if (from < 0 || from >= kBookmarkSlots || to < 0 || to >= kBookmarkSlots || !m_slots[from])
        return false;
    if (from == to)
        return true;
    auto before = m_slots;
    Bookmark moving = std::move(*m_slots[from]);
    m_slots[from].reset();
    if (!m_slots[to]) {
        m_slots[to] = std::move(moving);
        return true;
    }
    int first = to - to % kBookmarksPerPage;
    int last = first + kBookmarksPerPage - 1;
    // Each slot takes the bookmark next to it, and the moved one lands in to last, so none is left
    // holding what was moved out of it.
    for (int empty = to + 1; empty <= last; ++empty) {
        if (m_slots[empty])
            continue;
        for (int slot = empty; slot > to; --slot)
            m_slots[slot] = std::move(m_slots[slot - 1]);
        m_slots[to] = std::move(moving);
        return true;
    }
    for (int empty = to - 1; empty >= first; --empty) {
        if (m_slots[empty])
            continue;
        for (int slot = empty; slot < to; ++slot)
            m_slots[slot] = std::move(m_slots[slot + 1]);
        m_slots[to] = std::move(moving);
        return true;
    }
    m_slots = std::move(before);
    return false;
}

bool Bookmarks::icon(const std::string& url, BookmarkIcon& icon) const
{
    std::string contents;
    if (!Present::readFile(iconPath(url), contents, SIZE_MAX) || contents.size() < 8 || contents.compare(0, 4, "BIC1"))
        return false;
    auto byte = [&](size_t at) { return static_cast<uint32_t>(static_cast<unsigned char>(contents[at])); };
    int width = byte(4) << 8 | byte(5);
    int height = byte(6) << 8 | byte(7);
    if (width < 1 || height < 1 || width > kBookmarkIconSize || height > kBookmarkIconSize
        || contents.size() != 8 + static_cast<size_t>(width) * height * 4)
        return false;
    icon.width = width;
    icon.height = height;
    icon.pixels.resize(static_cast<size_t>(width) * height);
    for (size_t pixel = 0; pixel < icon.pixels.size(); ++pixel) {
        size_t at = 8 + pixel * 4;
        icon.pixels[pixel] = byte(at) << 24 | byte(at + 1) << 16 | byte(at + 2) << 8 | byte(at + 3);
    }
    return true;
}

bool Bookmarks::setIcon(const std::string& url, const uint32_t* pixels, int width, int height, BookmarkIcon* kept)
{
    if (find(url) < 0 || !pixels || width < 1 || height < 1)
        return false;
    // Every step-th pixel each way, for an icon bigger than a kept one can be.
    int step = (std::max(width, height) + kBookmarkIconSize - 1) / kBookmarkIconSize;
    int keptWidth = (width + step - 1) / step;
    int keptHeight = (height + step - 1) / step;
    std::string contents = "BIC1";
    contents += static_cast<char>(keptWidth >> 8);
    contents += static_cast<char>(keptWidth);
    contents += static_cast<char>(keptHeight >> 8);
    contents += static_cast<char>(keptHeight);
    if (kept) {
        kept->width = keptWidth;
        kept->height = keptHeight;
        kept->pixels.clear();
    }
    for (int y = 0; y < keptHeight; ++y) {
        for (int x = 0; x < keptWidth; ++x) {
            uint32_t pixel = pixels[static_cast<size_t>(y) * step * width + static_cast<size_t>(x) * step];
            if (kept)
                kept->pixels.push_back(pixel);
            contents += static_cast<char>(pixel >> 24);
            contents += static_cast<char>(pixel >> 16);
            contents += static_cast<char>(pixel >> 8);
            contents += static_cast<char>(pixel);
        }
    }
    onWriter([folder = m_folder] {
        mkdir(folder.c_str(), 0777);
        mkdir((folder + "/icons").c_str(), 0777);
    });
    return writeFile(iconPath(url), contents);
}

} // namespace BiscottiWeb
