// What Copy kept, for the rest of the run, and the cuts text gets on its way there or to a search.

#pragma once

#include <cstddef>
#include <string>

namespace BiscottiWeb {

// text cut to at most bytes, back to the start of a UTF-8 character so none is split.
inline std::string utf8Cut(const std::string& text, size_t bytes)
{
    if (text.size() <= bytes)
        return text;
    size_t end = bytes;
    while (end > 0 && (static_cast<unsigned char>(text[end]) & 0xc0) == 0x80)
        --end;
    return text.substr(0, end);
}

// Selected text as search terms: each run of spaces, tabs, line breaks and no-break spaces one space,
// none at either end, cut to bytes.
inline std::string searchTerms(const std::string& text, size_t bytes)
{
    std::string terms;
    bool space = false;
    for (size_t index = 0; index < text.size(); ++index) {
        unsigned char c = static_cast<unsigned char>(text[index]);
        bool blank = c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
        if (c == 0xc2 && index + 1 < text.size() && static_cast<unsigned char>(text[index + 1]) == 0xa0) {
            blank = true;
            ++index;
        }
        if (blank) {
            space = !terms.empty();
            continue;
        }
        if (space)
            terms += ' ';
        space = false;
        terms += static_cast<char>(c);
    }
    return utf8Cut(terms, bytes);
}

class Clipboard {
public:
    // Copy keeps up to 16 KB.
    static constexpr size_t kMost = 16 * 1024;

    // False for empty text, which leaves what was there.
    bool set(const std::string& text)
    {
        if (text.empty())
            return false;
        m_text = utf8Cut(text, kMost);
        return true;
    }
    const std::string& text() const { return m_text; }
    bool empty() const { return m_text.empty(); }

private:
    std::string m_text;
};

} // namespace BiscottiWeb
