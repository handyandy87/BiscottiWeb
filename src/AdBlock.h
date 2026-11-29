// Block Ads: the engine's ad filter over an Adblock Plus list on the SD card, the one AdListDownload
// puts together or the user's own. Biscotti Web ships no list. What's here decides whether the filter is on, checks the list before the engine
// reads it, says what the Settings row shows, and keeps the counts the row and adblock-log.txt get.

#pragma once

#include "OwnText.h"

#include "CardFile.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>
#include <string>
#include <sys/stat.h>

namespace BiscottiWeb {

// adblock.txt in Biscotti Web's folder.
constexpr const char* kAdBlockListName = "adblock.txt";
// The biggest list read. EasyList and EasyPrivacy with their element hiding rules taken out are about
// 2.8 MB together, and a list costs about 5 MB of heap for each MB of it once parsed, plus the text
// and the cache's copy while it parses.
constexpr uint64_t kAdBlockListMaxBytes = 4 * 1024 * 1024;
// How many lines adblock-log.txt keeps, the newest last.
constexpr size_t kAdBlockLogLines = 100;

// BISCOTTI_WEB_ADBLOCK: unset or 0 leaves it to Settings, 1 turns it on and off turns it off
// whatever Settings says.
enum class AdBlockSwitch {
    Settings,
    On,
    Off,
};

inline AdBlockSwitch adBlockSwitch(const char* value)
{
    if (value && !strcmp(value, "1"))
        return AdBlockSwitch::On;
    if (value && !strcmp(value, "off"))
        return AdBlockSwitch::Off;
    return AdBlockSwitch::Settings;
}

inline bool adBlockWanted(AdBlockSwitch which, bool setting)
{
    return which == AdBlockSwitch::On || (which == AdBlockSwitch::Settings && setting);
}

enum class AdListState {
    // No file, or an empty one.
    Missing,
    // Over kAdBlockListMaxBytes, so it isn't read.
    TooBig,
    // Not text: a NUL byte in its first 4 KiB, or no line that could be a rule.
    NotAList,
    // Fine to hand to the engine.
    Usable,
    // Handed to the engine, which is still reading it.
    Loading,
    // The engine's filter has it.
    Loaded,
    // The engine couldn't read it.
    Failed,
};

// What the start of a list says about it: head is its first bytes. A rule is any line that isn't
// blank, a ! comment or the [Adblock Plus] header.
inline bool looksLikeAdList(const std::string& head)
{
    if (head.find('\0') != std::string::npos)
        return false;
    size_t at = 0;
    while (at < head.size()) {
        size_t end = head.find('\n', at);
        if (end == std::string::npos)
            end = head.size();
        std::string line = head.substr(at, end - at);
        at = end + 1;
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
            line.pop_back();
        size_t first = line.find_first_not_of(" \t\xEF\xBB\xBF");
        if (first == std::string::npos || line[first] == '!' || line[first] == '[')
            continue;
        return true;
    }
    return false;
}

inline AdListState adListStateFor(bool exists, uint64_t size, const std::string& head)
{
    if (!exists || !size)
        return AdListState::Missing;
    if (size > kAdBlockListMaxBytes)
        return AdListState::TooBig;
    return looksLikeAdList(head) ? AdListState::Usable : AdListState::NotAList;
}

// Checks the list at path: its size, and its first 4 KiB.
inline AdListState checkAdList(const std::string& path, uint64_t& size)
{
    size = 0;
    struct stat info;
    if (stat(path.c_str(), &info) || !S_ISREG(info.st_mode))
        return AdListState::Missing;
    size = static_cast<uint64_t>(info.st_size);
    std::string head;
    if (size && size <= kAdBlockListMaxBytes) {
        char buffer[4096];
        ssize_t read = Present::readFileUpTo(path, buffer, sizeof(buffer));
        if (read < 0)
            return AdListState::Failed;
        head.assign(buffer, static_cast<size_t>(read));
    }
    return adListStateFor(true, size, head);
}

// The note under the Block Ads check.
inline std::string adBlockNote(bool on, AdListState state, unsigned blocked)
{
    switch (state) {
    case AdListState::Missing:
        return ownText("Own_AdList_None");
    case AdListState::TooBig:
        return ownText("Own_AdList_OverLimit");
    case AdListState::NotAList:
        return ownText("Own_AdList_InvalidLocal");
    case AdListState::Failed:
        return ownText("Own_AdList_Unreadable");
    case AdListState::Usable:
    case AdListState::Loading:
        return on ? ownText("Own_AdList_Reading") : ownText("Own_Common_Off");
    case AdListState::Loaded:
        break;
    }
    if (!on)
        return ownText("Own_Common_Off");
    return ownText("Own_AdList_Blocked", { std::to_string(blocked) });
}

// Whether the check can be used: there has to be a list to turn on.
inline bool adBlockUsable(AdListState state)
{
    return state == AdListState::Usable || state == AdListState::Loading || state == AdListState::Loaded;
}

// The host of url, without user, port or path, for adblock-log.txt. Empty for anything without
// one, such as a data: URL.
inline std::string adLogHost(const std::string& url)
{
    size_t scheme = url.find("://");
    if (scheme == std::string::npos)
        return { };
    size_t start = scheme + 3;
    size_t end = url.find_first_of("/?#", start);
    std::string authority = url.substr(start, end == std::string::npos ? std::string::npos : end - start);
    if (size_t at = authority.rfind('@'); at != std::string::npos)
        authority.erase(0, at + 1);
    if (!authority.empty() && authority[0] == '[')
        return authority.substr(0, authority.find(']') + 1);
    return authority.substr(0, authority.find(':'));
}

// adblock-log.txt's lines: a host and how many requests its page had blocked, one line a page, the
// last kAdBlockLogLines kept. Nothing else from the page goes in.
class AdBlockLog {
public:
    void add(double seconds, const std::string& url, unsigned blocked)
    {
        std::string host = adLogHost(url);
        if (host.empty())
            return;
        char line[320];
        snprintf(line, sizeof(line), "%.1f %s %u\n", seconds, host.c_str(), blocked);
        m_lines.push_back(line);
        while (m_lines.size() > kAdBlockLogLines)
            m_lines.pop_front();
    }
    std::string text() const
    {
        std::string out = "seconds since start, host, requests blocked\n";
        for (const auto& line : m_lines)
            out += line;
        return out;
    }
    size_t size() const { return m_lines.size(); }
    void clear() { m_lines.clear(); }

private:
    std::deque<std::string> m_lines;
};

} // namespace BiscottiWeb
