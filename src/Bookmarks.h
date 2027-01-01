// The bookmark book: 16 pages of 5 slots, each empty or holding a page's title and address, kept in
// a file on the SD card, with a copy of each bookmark's icon next to it, since the engine keeps none
// between runs. Bookmarks keep their slots, so a page can have gaps, as the console browser's book
// does.

#pragma once

#include "UserFileAside.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace BiscottiWeb {

constexpr int kBookmarkPages = 16;
constexpr int kBookmarksPerPage = 5;
constexpr int kBookmarkSlots = kBookmarkPages * kBookmarksPerPage;
// How many pixels across a kept icon can be. Bigger ones are scaled down.
constexpr int kBookmarkIconSize = 64;

struct Bookmark {
    std::string title;
    std::string url;
    // How much it's been opened from the book and the start page, and the last time, in seconds
    // since 1970 and 0 for never. Editing and moving a bookmark keep them.
    uint32_t score { 0 };
    int64_t lastVisit { 0 };
};

// 32-bit ARGB, width * 4 bytes a row.
struct BookmarkIcon {
    std::vector<uint32_t> pixels;
    int width { 0 };
    int height { 0 };
};

class Bookmarks {
public:
    // folder takes the book, bookmarks.txt, and an icons folder. Nothing is read until load().
    explicit Bookmarks(std::string folder, UserFileAside::Log log = nullptr);

    // Reads the book. False when it's missing or can't be read, which leaves it empty.
    bool load();
    bool hasUnreadFile() const { return m_file.unread(); }
    // Hands the book to the SD card writer, which moves an unread file aside before writing.
    // A save that a later one comes after before it runs is skipped.
    bool save() const;
    // True once after a save the writer couldn't make. Safe from any thread.
    bool takeSaveFailure() { return m_saveFailed->exchange(false); }

    const std::optional<Bookmark>& at(int slot) const { return m_slots[slot]; }
    int count() const;
    bool full() const { return count() == kBookmarkSlots; }
    // The slot holding url, -1 for none.
    int find(const std::string& url) const;
    // Puts a bookmark in the first empty slot and returns that slot, -1 when the book is full.
    int add(Bookmark);
    // A new address takes the old one's icon along.
    void update(int slot, Bookmark);
    // When the book last opened the long way, in seconds since 1970, 0 for never.
    int64_t longOpenedAt() const { return m_longOpenedAt; }
    void setLongOpenedAt(int64_t at) { m_longOpenedAt = at; }
    // The spread the book was left at, for the next start.
    int spread() const { return m_spread; }
    void setSpread(int spread) { m_spread = spread; }
    // Whether the TV's curtain was closed.
    bool curtain() const { return m_curtain; }
    void setCurtain(bool closed) { m_curtain = closed; }
    // Counts an opening from the book or the start page.
    void visit(int slot, int64_t now);
    // The icon goes too, unless another bookmark has the same address.
    void remove(int slot);
    // Moves the bookmark at from to the slot to. An empty slot takes it as it is. A taken one
    // pushes the bookmarks from there along the page into an empty slot on it, the first after it
    // or else the last before it. False when that page has no room, which leaves the book as it
    // was.
    bool move(int from, int to);

    // The icon kept for the bookmark at url. False when there's none.
    bool icon(const std::string& url, BookmarkIcon&) const;
    // Keeps an icon for the bookmark at url, handed to the SD card writer, and puts what's kept in
    // kept when it's given, since the file isn't there until the writer gets to it. False when
    // there's no such bookmark.
    bool setIcon(const std::string& url, const uint32_t* pixels, int width, int height, BookmarkIcon* kept = nullptr);

private:
    std::string bookPath() const;
    std::string iconPath(const std::string& url) const;

    std::string m_folder;
    UserFileAside m_file;
    std::array<std::optional<Bookmark>, kBookmarkSlots> m_slots;
    int64_t m_longOpenedAt { 0 };
    int m_spread { 0 };
    bool m_curtain { false };
    std::shared_ptr<std::atomic<bool>> m_saveFailed { std::make_shared<std::atomic<bool>>(false) };
    // Counts saves asked for, so the writer only runs the latest.
    std::shared_ptr<std::atomic<uint32_t>> m_saves { std::make_shared<std::atomic<uint32_t>>(0) };
};

} // namespace BiscottiWeb
