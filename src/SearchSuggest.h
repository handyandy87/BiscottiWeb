// WordSearch's suggestions: the address a search engine's suggestions come from, reading its answer,
// the two columns of five rows (BtnSuggest) with the arrows that page through them, the boxes a touch
// lands in, and a thread that fetches while the text is typed. The model is pure, so the Mac checks
// it. The typed text goes to the engine, so Session only starts any of this when
// BISCOTTI_WEB_SEARCH_SUGGEST is 1.

#pragma once

#include "DialogForm.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace BiscottiWeb {

constexpr int kSuggestColumns = 2;
constexpr int kSuggestRows = 5;
constexpr int kSuggestPerPage = kSuggestColumns * kSuggestRows;
// The most it keeps of an answer, and of one suggestion.
constexpr size_t kSuggestMax = 30;
constexpr size_t kSuggestLength = 200;
// The text that's sent is cut to this many bytes, at a character.
constexpr size_t kSuggestQueryMax = 100;
// How long the text sits still before it asks, in milliseconds.
constexpr double kSuggestQuietMs = 250;

inline std::string suggestEncode(const std::string& text)
{
    static const char* hex = "0123456789ABCDEF";
    std::string out;
    for (char character : text) {
        unsigned char byte = static_cast<unsigned char>(character);
        bool plain = (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z') || (byte >= '0' && byte <= '9') || byte == '-' || byte == '_' || byte == '.' || byte == '~';
        if (plain)
            out += character;
        else {
            out += '%';
            out += hex[byte >> 4];
            out += hex[byte & 15];
        }
    }
    return out;
}

// The text as it's sent: trimmed, cut at a character, empty for text with nothing to ask about.
inline std::string suggestQuery(const std::string& text)
{
    size_t start = text.find_first_not_of(" \t\r\n");
    if (start == std::string::npos)
        return { };
    std::string query = text.substr(start, kSuggestQueryMax);
    if (text.size() - start > kSuggestQueryMax) {
        while (!query.empty() && (static_cast<unsigned char>(query.back()) & 0xc0) == 0x80)
            query.pop_back();
        if (!query.empty() && static_cast<unsigned char>(query.back()) >= 0xc0)
            query.pop_back();
    }
    size_t end = query.find_last_not_of(" \t\r\n");
    return end == std::string::npos ? std::string() : query.substr(0, end + 1);
}

inline std::string suggestURL(bool yahoo, const std::string& text)
{
    std::string query = suggestQuery(text);
    if (query.empty())
        return { };
    if (yahoo)
        return "https://search.yahoo.com/sugg/gossip/gossip-us-ytd/?output=sd1&command=" + suggestEncode(query);
    return "https://suggestqueries.google.com/complete/search?client=firefox&q=" + suggestEncode(query);
}

namespace suggest_detail {

inline void appendUtf8(std::string& out, uint32_t code)
{
    if (code < 0x80)
        out += static_cast<char>(code);
    else if (code < 0x800) {
        out += static_cast<char>(0xc0 | (code >> 6));
        out += static_cast<char>(0x80 | (code & 0x3f));
    } else if (code < 0x10000) {
        out += static_cast<char>(0xe0 | (code >> 12));
        out += static_cast<char>(0x80 | ((code >> 6) & 0x3f));
        out += static_cast<char>(0x80 | (code & 0x3f));
    } else {
        out += static_cast<char>(0xf0 | (code >> 18));
        out += static_cast<char>(0x80 | ((code >> 12) & 0x3f));
        out += static_cast<char>(0x80 | ((code >> 6) & 0x3f));
        out += static_cast<char>(0x80 | (code & 0x3f));
    }
}

inline int hexValue(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    return -1;
}

inline bool hex4(const std::string& body, size_t at, uint32_t& code)
{
    code = 0;
    if (at + 4 > body.size())
        return false;
    for (size_t index = 0; index < 4; ++index) {
        int value = hexValue(body[at + index]);
        if (value < 0)
            return false;
        code = code * 16 + static_cast<uint32_t>(value);
    }
    return true;
}

// The JSON string whose opening quote is at body[at], read into out. at is left after the closing
// quote. False for one that doesn't close.
inline bool readString(const std::string& body, size_t& at, std::string& out)
{
    out.clear();
    ++at;
    while (at < body.size()) {
        char c = body[at++];
        if (c == '"')
            return true;
        if (c != '\\') {
            out += c;
            continue;
        }
        if (at >= body.size())
            return false;
        char escape = body[at++];
        switch (escape) {
        case 'n':
        case 't':
        case 'r':
            out += ' ';
            break;
        case 'b':
        case 'f':
            break;
        case 'u': {
            uint32_t code;
            if (!hex4(body, at, code))
                return false;
            at += 4;
            if (code >= 0xd800 && code < 0xdc00 && at + 6 <= body.size() && body[at] == '\\' && body[at + 1] == 'u') {
                uint32_t low;
                if (hex4(body, at + 2, low) && low >= 0xdc00 && low < 0xe000) {
                    code = 0x10000 + ((code - 0xd800) << 10) + (low - 0xdc00);
                    at += 6;
                }
            }
            appendUtf8(out, code);
            break;
        }
        default:
            out += escape;
        }
    }
    return false;
}

inline void keep(std::vector<std::string>& found, std::string text, const std::string& typed)
{
    if (text.size() > kSuggestLength)
        text.resize(kSuggestLength);
    if (text.empty() || text == typed || found.size() >= kSuggestMax)
        return;
    for (auto& have : found) {
        if (have == text)
            return;
    }
    found.push_back(std::move(text));
}

} // namespace suggest_detail

// Google's answer is ["typed",["one","two",...],...]. Yahoo's is an object whose "r" array holds
// objects with the suggestion under "k" ("key" in older answers), possibly inside a function call.
// Text that isn't either gives nothing. The typed text itself isn't a suggestion.
inline std::vector<std::string> parseSuggestions(bool yahoo, const std::string& body, const std::string& typed)
{
    using namespace suggest_detail;
    std::vector<std::string> found;
    std::string text;
    if (!yahoo) {
        size_t at = body.find('[');
        if (at == std::string::npos)
            return found;
        // The first string is the query, then comes the array of suggestions.
        at = body.find('"', at);
        if (at == std::string::npos || !readString(body, at, text))
            return found;
        at = body.find('[', at);
        if (at == std::string::npos)
            return found;
        ++at;
        while (at < body.size() && body[at] != ']') {
            if (body[at] == '"') {
                if (!readString(body, at, text))
                    break;
                keep(found, text, typed);
            } else
                ++at;
        }
        return found;
    }
    size_t at = 0;
    while (at < body.size()) {
        at = body.find('"', at);
        if (at == std::string::npos)
            break;
        std::string name;
        if (!readString(body, at, name))
            break;
        size_t after = body.find_first_not_of(" \t\r\n", at);
        if (after == std::string::npos || body[after] != ':' || (name != "k" && name != "key"))
            continue;
        after = body.find_first_not_of(" \t\r\n", after + 1);
        if (after == std::string::npos || body[after] != '"')
            continue;
        if (!readString(body, after, text))
            break;
        at = after;
        keep(found, text, typed);
    }
    return found;
}

// Where WordSearch's parts are, in GamePad pixels: BtnSuggest's slots (310x42, 41 apart down and 309
// across), the paging arrows at the right, the engine switch at the left of the text box and the
// delete button at its right end.
inline FormBox suggestBox(int slot)
{
    int column = slot % kSuggestColumns;
    int row = slot / kSuggestColumns;
    return { 151.0 + column * 309.0, 46.0 + row * 41.0, 310, 42 };
}
constexpr FormBox kSuggestArrowUp { 773.439, 54.725, 77.121, 54.549 };
constexpr FormBox kSuggestArrowDown { 773.439, 120.725, 77.121, 54.549 };
constexpr FormBox kSuggestSwitch { 0, 3, 143, 40 };
constexpr FormBox kSuggestDelete { 796, 3, 40, 40 };
// The band the whole screen takes: the text box over the suggestions.
constexpr FormBox kSuggestBand { 0, 0, 854, 256 };

// What the shell draws of WordSearch: the text, the engine, the page of suggestions and the arrows that
// page them. Not up for none.
struct SearchBandState {
    bool up { false };
    std::string text;
    bool yahoo { false };
    std::vector<std::string> items;
    bool prev { false };
    bool next { false };
    // The slot a finger is holding, or -1.
    int pressed { -1 };
    bool operator==(const SearchBandState&) const = default;
};

enum class SuggestPart { None, Item, ArrowUp, ArrowDown, Switch, Delete };

struct SuggestHit {
    SuggestPart part { SuggestPart::None };
    // For an item: its slot on the page.
    int slot { -1 };
    bool operator==(const SuggestHit&) const = default;
};

// A press held on a part of the band stays on it while the finger is over the same part, and is let
// go of for good once the finger leaves it.
inline SuggestHit stillHeld(const SuggestHit& held, const SuggestHit& under)
{
    return held == under ? held : SuggestHit { };
}

// The suggestions as they're paged: ten to a page, the arrows moving a page.
class SuggestPager {
public:
    void set(std::vector<std::string> items)
    {
        m_items = std::move(items);
        m_page = 0;
    }
    void clear() { set({ }); }
    bool empty() const { return m_items.empty(); }
    size_t size() const { return m_items.size(); }
    int page() const { return m_page; }
    int pages() const { return m_items.empty() ? 0 : static_cast<int>((m_items.size() + kSuggestPerPage - 1) / kSuggestPerPage); }
    bool hasPrev() const { return m_page > 0; }
    bool hasNext() const { return m_page + 1 < pages(); }
    bool step(int direction)
    {
        int moved = m_page + (direction < 0 ? -1 : 1);
        if (moved < 0 || moved >= pages())
            return false;
        m_page = moved;
        return true;
    }
    // What's on this page, in slot order: across then down.
    std::vector<std::string> visible() const
    {
        std::vector<std::string> shown;
        for (size_t index = static_cast<size_t>(m_page) * kSuggestPerPage; index < m_items.size() && shown.size() < kSuggestPerPage; ++index)
            shown.push_back(m_items[index]);
        return shown;
    }
    // The suggestion in a slot of the page, or null.
    const std::string* at(int slot) const
    {
        size_t index = static_cast<size_t>(m_page) * kSuggestPerPage + static_cast<size_t>(slot);
        return slot >= 0 && slot < kSuggestPerPage && index < m_items.size() ? &m_items[index] : nullptr;
    }
    SuggestHit hit(double x, double y) const
    {
        if (kSuggestDelete.contains(x, y))
            return { SuggestPart::Delete, -1 };
        if (kSuggestSwitch.contains(x, y))
            return { SuggestPart::Switch, -1 };
        if (hasPrev() && kSuggestArrowUp.contains(x, y))
            return { SuggestPart::ArrowUp, -1 };
        if (hasNext() && kSuggestArrowDown.contains(x, y))
            return { SuggestPart::ArrowDown, -1 };
        int shown = static_cast<int>(visible().size());
        for (int slot = 0; slot < shown; ++slot) {
            if (suggestBox(slot).contains(x, y))
                return { SuggestPart::Item, slot };
        }
        return { };
    }

private:
    std::vector<std::string> m_items;
    int m_page { 0 };
};

// Waits for the text to sit still, then says what to ask for. Each ask has a number, and an answer
// that isn't for the last number is out of date.
class SuggestSchedule {
public:
    // The text changed at now. True when it's different from what was there, so the suggestions
    // shown are for other text.
    bool typed(const std::string& text, double now)
    {
        if (text == m_text)
            return false;
        m_text = text;
        m_changedAt = now;
        m_waiting = true;
        return true;
    }
    // The text to ask about once it has been still for kSuggestQuietMs, with its number in ask; empty
    // before that or when there's nothing to ask.
    std::string due(double now, uint64_t& ask)
    {
        if (!m_waiting || now - m_changedAt < kSuggestQuietMs)
            return { };
        m_waiting = false;
        ask = ++m_asked;
        return m_text;
    }
    bool current(uint64_t ask) const { return ask == m_asked && !m_waiting; }
    const std::string& text() const { return m_text; }
    void reset()
    {
        m_text.clear();
        m_waiting = false;
        ++m_asked;
    }

private:
    std::string m_text;
    double m_changedAt { 0 };
    bool m_waiting { false };
    uint64_t m_asked { 0 };
};

// Fetches one address at a time on its own thread, the newest asked for winning over any still
// waiting. Fetch gives the body of the answer, false for a failed one.
class SuggestFetcher {
public:
    using Fetch = std::function<bool(const std::string& url, std::string& body)>;
    struct Result {
        uint64_t ask { 0 };
        bool yahoo { false };
        std::string typed;
        bool ok { false };
        std::string body;
    };

    explicit SuggestFetcher(Fetch fetch)
        : m_fetch(std::move(fetch))
        , m_thread([this] { run(); })
    {
    }
    ~SuggestFetcher()
    {
        {
            std::lock_guard<std::mutex> hold(m_lock);
            m_quit = true;
        }
        m_wake.notify_all();
        m_thread.join();
    }
    void ask(uint64_t ask, bool yahoo, const std::string& typed)
    {
        {
            std::lock_guard<std::mutex> hold(m_lock);
            m_want = Result { ask, yahoo, typed, false, { } };
            m_hasWant = true;
        }
        m_wake.notify_all();
    }
    // The newest finished answer, once.
    bool take(Result& result)
    {
        std::lock_guard<std::mutex> hold(m_lock);
        if (!m_hasDone)
            return false;
        result = std::move(m_done);
        m_hasDone = false;
        return true;
    }

private:
    void run()
    {
        for (;;) {
            Result job;
            {
                std::unique_lock<std::mutex> hold(m_lock);
                m_wake.wait(hold, [this] { return m_quit || m_hasWant; });
                if (m_quit)
                    return;
                job = std::move(m_want);
                m_hasWant = false;
            }
            std::string url = suggestURL(job.yahoo, job.typed);
            job.ok = !url.empty() && m_fetch(url, job.body);
            std::lock_guard<std::mutex> hold(m_lock);
            m_done = std::move(job);
            m_hasDone = true;
        }
    }

    Fetch m_fetch;
    std::mutex m_lock;
    std::condition_variable m_wake;
    Result m_want;
    Result m_done;
    bool m_hasWant { false };
    bool m_hasDone { false };
    bool m_quit { false };
    std::thread m_thread;
};

} // namespace BiscottiWeb
