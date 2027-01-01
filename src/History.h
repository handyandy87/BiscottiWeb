// The pages visited, kept in history.txt in the user's folder on the SD card, newest first, one for each
// address, so a page seen again moves to the top with the new time. At most kHistoryMax of them, the
// oldest dropped. A file that's missing or doesn't parse gives an empty list.

#pragma once

#include "HistoryModel.h"
#include "UserFileAside.h"

#include <string>
#include <vector>

namespace BiscottiWeb {

class History {
public:
    // folder takes history.txt. Nothing is read until load().
    explicit History(std::string folder, UserFileAside::Log log = nullptr);

    // Reads the list. False when it's missing or can't be read, which leaves it empty.
    bool load();
    // Hands the list to the SD card writer, which moves an unread file aside before writing.
    bool save() const;

    const std::vector<HistoryEntry>& entries() const { return m_entries; }
    // Puts a page at the top with now as its time, in place of the one with the same stored address. An
    // empty title keeps the one it had. False when the address isn't one historyStoredUrl keeps.
    bool add(const std::string& url, const std::string& title, int64_t now);
    // Drops the entry at index.
    void remove(size_t index);
    void clear() { m_entries.clear(); }
    // The index of an address, -1 for none.
    int find(const std::string& url) const;

private:
    std::string path() const;

    std::string m_folder;
    UserFileAside m_file;
    std::vector<HistoryEntry> m_entries;
};

} // namespace BiscottiWeb
