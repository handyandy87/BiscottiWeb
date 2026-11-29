// History.h's file: a first line naming the format, then a line for each page with its time, address and
// title between tabs, newest first. Backslashes, tabs and line breaks in an address or title are written
// as \\, \t and \n.

#include "History.h"

#include "CardFile.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <sys/stat.h>
#include <wiiucompat.h>

namespace BiscottiWeb {

namespace {

const char* const kFormat = "Biscotti Web history 1";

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

// A title cut to kHistoryTitleMax bytes, not in the middle of a character.
std::string cutTitle(std::string title)
{
    if (title.size() <= kHistoryTitleMax)
        return title;
    size_t at = kHistoryTitleMax;
    while (at > 0 && (static_cast<unsigned char>(title[at]) & 0xc0) == 0x80)
        --at;
    title.resize(at);
    return title;
}

} // namespace

History::History(std::string folder)
    : m_folder(std::move(folder))
{
}

std::string History::path() const
{
    return m_folder + "/history.txt";
}

bool History::load()
{
    m_entries.clear();
    // A save that got cut off left history.txt.new.
    wiiu_recover_file(path().c_str());
    std::string text;
    if (!Present::readFile(path(), text, SIZE_MAX))
        return false;
    size_t at = 0;
    bool first = true;
    while (at < text.size() && m_entries.size() < kHistoryMax) {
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
        size_t urlStart = line.find('\t');
        size_t titleStart = urlStart == std::string::npos ? std::string::npos : line.find('\t', urlStart + 1);
        if (titleStart == std::string::npos)
            continue;
        char* numberEnd = nullptr;
        long long time = strtoll(line.c_str(), &numberEnd, 10);
        if (numberEnd != line.c_str() + urlStart || time < 0)
            continue;
        std::string url = unescape(line.substr(urlStart + 1, titleStart - urlStart - 1));
        if (url.empty() || url.size() > kHistoryUrlMax || find(url) >= 0)
            continue;
        m_entries.push_back({ url, cutTitle(unescape(line.substr(titleStart + 1))), time });
    }
    return !first;
}

bool History::save() const
{
    std::string contents = std::string(kFormat) + "\n";
    for (const auto& entry : m_entries)
        contents += std::to_string(entry.time) + "\t" + escape(entry.url) + "\t" + escape(entry.title) + "\n";
    std::string folder = m_folder;
    wiiu_writer_call([](void* context) {
        std::unique_ptr<std::string> folder(static_cast<std::string*>(context));
        mkdir(folder->c_str(), 0777);
    }, new std::string(folder));
    wiiu_writer_save(path().c_str(), contents.data(), contents.size());
    return true;
}

bool History::add(const std::string& url, const std::string& title, int64_t now)
{
    std::string stored = historyStoredUrl(url);
    if (stored.empty())
        return false;
    std::string name = cutTitle(title);
    int at = find(stored);
    if (at >= 0) {
        if (name.empty())
            name = m_entries[at].title;
        m_entries.erase(m_entries.begin() + at);
    }
    m_entries.insert(m_entries.begin(), { stored, name, now });
    if (m_entries.size() > kHistoryMax)
        m_entries.resize(kHistoryMax);
    return true;
}

void History::remove(size_t index)
{
    if (index < m_entries.size())
        m_entries.erase(m_entries.begin() + index);
}

int History::find(const std::string& url) const
{
    for (size_t at = 0; at < m_entries.size(); ++at) {
        if (m_entries[at].url == url)
            return static_cast<int>(at);
    }
    return -1;
}

} // namespace BiscottiWeb
