// The tabs left open, kept in tabs.txt on the SD card and reopened at the next start. A tab's address
// and title are all it keeps: no form data, no cookies, no history behind the page. At most six tabs,
// like the console browser. A file that's missing or doesn't parse gives no tabs.
#pragma once

#include "HistoryModel.h"

#include <algorithm>
#include <cstdlib>
#include <string>
#include <vector>

namespace BiscottiWeb {

constexpr int kSavedTabsMax = 6;
// Longest address and title kept, in bytes. A longer address is cut at its last ? until it fits, and
// left out when it has none.
constexpr size_t kSavedAddressMax = 2048;
constexpr size_t kSavedTitleMax = 200;

struct SavedTab {
    // Empty for a tab that showed the start page.
    std::string address;
    std::string title;
};

struct SavedTabs {
    std::vector<SavedTab> tabs;
    int current { 0 };
};

inline const char* savedTabsFormat() { return "Biscotti Web tabs 1"; }

inline std::string savedTabsEscape(const std::string& text)
{
    std::string out;
    for (char character : text) {
        if (character == '\\')
            out += "\\\\";
        else if (character == '\t')
            out += "\\t";
        else if (character == '\n')
            out += "\\n";
        else if (character != '\r')
            out += character;
    }
    return out;
}

inline std::string savedTabsUnescape(const std::string& text)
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

// Only pages that came over the network come back. A data:, file: or about: tab opens on the start
// page, and so does an address with a control character in it.
inline bool savedAddressOk(const std::string& address)
{
    if (address.size() > kSavedAddressMax)
        return false;
    bool web = address.rfind("http://", 0) == 0 || address.rfind("https://", 0) == 0;
    if (!web || address.size() <= 8)
        return false;
    return std::none_of(address.begin(), address.end(), [](unsigned char c) { return c < 0x20 || c == 0x7f; });
}

// The address as tabs.txt keeps it: the user name and password a site address can carry cut out, and
// on a sign-in page the query and the fragment too, which hold tokens and one-time codes. Any other
// page keeps them so it comes back as it was, minus the query pairs history drops and a fragment that
// names a credential.
inline std::string savedTabAddress(const std::string& address)
{
    auto parts = history_detail::split(address);
    if (!parts.ok)
        return address;
    size_t start = address.find("://") + 3;
    size_t end = address.find_first_of("/?#", start);
    std::string authority = address.substr(start, end == std::string::npos ? std::string::npos : end - start);
    std::string rest = end == std::string::npos ? std::string() : address.substr(end);
    size_t atSign = authority.rfind('@');
    if (atSign != std::string::npos)
        authority.erase(0, atSign + 1);
    if (historySignInPage(address)) {
        size_t cut = rest.find_first_of("?#");
        if (cut != std::string::npos)
            rest.erase(cut);
    } else if (parts.hasQuery || parts.hasFragment) {
        rest.erase(rest.find_first_of("?#"));
        std::string query = historyQueryWithoutSecrets(parts.query);
        if (!query.empty())
            rest += "?" + query;
        if (parts.hasFragment && historyCutSecretValues(parts.fragment) == parts.fragment)
            rest += "#" + parts.fragment;
    }
    return address.substr(0, start) + authority + rest;
}

inline std::string savedTitleCut(const std::string& title)
{
    if (title.size() <= kSavedTitleMax)
        return title;
    size_t end = kSavedTitleMax;
    // Not in the middle of a UTF-8 sequence.
    while (end > 0 && (static_cast<unsigned char>(title[end]) & 0xc0) == 0x80)
        --end;
    return title.substr(0, end);
}

// The file for tabs, the one showing being current. A tab whose address isn't kept goes in as the
// start page.
inline std::string serializeSavedTabs(const SavedTabs& saved, int* cut = nullptr)
{
    std::string out = std::string(savedTabsFormat()) + "\n";
    int count = std::min<int>(static_cast<int>(saved.tabs.size()), kSavedTabsMax);
    out += "current\t" + std::to_string(std::clamp(saved.current, 0, std::max(count - 1, 0))) + "\n";
    for (int index = 0; index < count; ++index) {
        const SavedTab& tab = saved.tabs[index];
        std::string address = savedTabAddress(tab.address);
        bool tooLong = address.size() > kSavedAddressMax;
        while (address.size() > kSavedAddressMax) {
            size_t query = address.rfind('?');
            if (query == std::string::npos)
                break;
            address.erase(query);
        }
        if (tooLong && cut && address.size() <= kSavedAddressMax)
            ++*cut;
        if (savedAddressOk(address))
            out += "tab\t" + savedTabsEscape(address) + "\t" + savedTabsEscape(savedTitleCut(tab.title)) + "\n";
        else
            out += "start\n";
    }
    return out;
}

// False for a file that isn't a tabs file, which leaves saved empty. Lines it doesn't know are
// skipped, and tabs past the sixth are dropped.
inline bool parseSavedTabs(const std::string& text, SavedTabs& saved)
{
    saved = { };
    size_t at = 0;
    bool first = true;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos)
            end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (first) {
            first = false;
            if (line != savedTabsFormat())
                return false;
            continue;
        }
        if (line.rfind("current\t", 0) == 0) {
            char* stop = nullptr;
            long value = strtol(line.c_str() + 8, &stop, 10);
            if (stop != line.c_str() + 8 && value >= 0 && value < 1000)
                saved.current = static_cast<int>(value);
        } else if (line == "start") {
            if (static_cast<int>(saved.tabs.size()) < kSavedTabsMax)
                saved.tabs.push_back({ });
        } else if (line.rfind("tab\t", 0) == 0) {
            size_t split = line.find('\t', 4);
            std::string address = savedTabsUnescape(line.substr(4, split == std::string::npos ? std::string::npos : split - 4));
            std::string title = split == std::string::npos ? std::string() : savedTabsUnescape(line.substr(split + 1));
            if (static_cast<int>(saved.tabs.size()) < kSavedTabsMax)
                saved.tabs.push_back(savedAddressOk(address) ? SavedTab { address, savedTitleCut(title) } : SavedTab { });
        }
    }
    if (first)
        return false;
    if (saved.current >= static_cast<int>(saved.tabs.size()))
        saved.current = 0;
    return true;
}

// Whether the tabs need writing now: something changed, and at least minGapMs since the last write,
// so a page that keeps changing its title doesn't write the card every frame.
struct SavedTabsClock {
    bool dirty { false };
    double lastWrite { -1e12 };
    void changed() { dirty = true; }
    bool due(double now, double minGapMs) const { return dirty && now - lastWrite >= minGapMs; }
    void wrote(double now)
    {
        dirty = false;
        lastWrite = now;
    }
};

} // namespace BiscottiWeb
