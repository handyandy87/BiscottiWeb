// The manual's mode, apart from drawing: which page is the manual, its contents read from
// manual.html's headings, the scripts that jump to one and back, and the contents list's cursor
// and scroll.

#pragma once

#include <algorithm>
#include <string>
#include <vector>

namespace BiscottiWeb {

// One entry of the contents: the id of an h2 in manual.html and its text.
struct ManualHeading {
    std::string id;
    std::string text;

    bool operator==(const ManualHeading&) const = default;
};

// The h2 headings of the page that have an id, in order, with their markup dropped and the
// entities a heading uses spelled out. Ids keep only letters, digits, - and _, so they go into a
// script as they are, and a heading whose id has anything else is left out.
inline std::vector<ManualHeading> manualHeadings(const std::string& html)
{
    std::vector<ManualHeading> headings;
    size_t at = 0;
    while ((at = html.find("<h2", at)) != std::string::npos) {
        size_t close = html.find('>', at);
        size_t end = close == std::string::npos ? close : html.find("</h2>", close);
        if (end == std::string::npos)
            break;
        std::string tag = html.substr(at, close - at);
        at = end + 5;
        size_t idAt = tag.find(" id=\"");
        if (idAt == std::string::npos)
            continue;
        idAt += 5;
        size_t idEnd = tag.find('"', idAt);
        if (idEnd == std::string::npos)
            continue;
        std::string id = tag.substr(idAt, idEnd - idAt);
        bool plain = !id.empty() && std::all_of(id.begin(), id.end(), [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
        });
        if (!plain)
            continue;
        std::string text;
        bool inTag = false;
        for (size_t i = close + 1; i < end; ++i) {
            char c = html[i];
            if (c == '<')
                inTag = true;
            else if (c == '>')
                inTag = false;
            else if (!inTag)
                text += c;
        }
        struct Entity {
            const char* name;
            const char* text;
        };
        for (auto [name, spelled] : { Entity { "&lt;", "<" }, Entity { "&gt;", ">" }, Entity { "&quot;", "\"" }, Entity { "&#39;", "'" }, Entity { "&amp;", "&" } }) {
            std::string from = name;
            for (size_t found = 0; (found = text.find(from, found)) != std::string::npos; found += 1)
                text.replace(found, from.size(), spelled);
        }
        headings.push_back({ id, text });
    }
    return headings;
}

// Whether a page's address is a packed page's, with or without a fragment after it. packedAddress is
// the data: address the page loads as. More base64 after it is another page, so a prefix isn't enough.
inline bool isPackedPage(const std::string& url, const std::string& packedAddress)
{
    if (packedAddress.empty() || url.size() < packedAddress.size() || url.compare(0, packedAddress.size(), packedAddress))
        return false;
    return url.size() == packedAddress.size() || url[packedAddress.size()] == '#';
}

// How far below the top of the page a heading lands after a jump, in CSS pixels, so the top bar
// doesn't cover it.
constexpr int kManualJumpMargin = 40;

// Keeps where the page was scrolled to on a stack in the page, then scrolls the heading with that
// id to the top. Ids come from manualHeadings, so they need no quoting.
inline std::string manualJumpScript(const std::string& id)
{
    return "(function(){var e=document.getElementById('" + id + "');if(!e)return;"
           "var s=window.biscottiWebManualStack||(window.biscottiWebManualStack=[]);s.push(window.scrollY);"
           "window.scrollTo(0,Math.max(0,e.getBoundingClientRect().top+window.scrollY-"
        + std::to_string(kManualJumpMargin) + "));})()";
}

// Scrolls back to where the last jump left from.
inline std::string manualBackScript()
{
    return "(function(){var s=window.biscottiWebManualStack;if(s&&s.length)window.scrollTo(0,s.pop());})()";
}

// The manual toolbar's buttons.
enum class ManualButton {
    None,
    Contents,
    Close,
    Back,
};

inline const char* manualButtonName(ManualButton button)
{
    switch (button) {
    case ManualButton::Contents:
        return "Contents";
    case ManualButton::Close:
        return "Close";
    case ManualButton::Back:
        return "Back";
    default:
        return "none";
    }
}

// The contents list: which row the cursor is on and the first row showing. rows is how many show
// at once. The cursor stays in view, and a scroll stops at either end.
class TocList {
public:
    static constexpr int kRows = 9;

    void setCount(int count)
    {
        m_count = std::max(0, count);
        m_cursor = m_count ? std::clamp(m_cursor, 0, m_count - 1) : -1;
        m_top = std::clamp(m_top, 0, maxTop());
    }
    int count() const { return m_count; }
    int cursor() const { return m_cursor; }
    int top() const { return m_top; }
    int maxTop() const { return std::max(0, m_count - kRows); }

    // Opening puts the cursor on the first row.
    void reset()
    {
        m_cursor = m_count ? 0 : -1;
        m_top = 0;
    }
    // Up or down by step rows, false at an end.
    bool move(int step)
    {
        if (!m_count)
            return false;
        int next = std::clamp(m_cursor + step, 0, m_count - 1);
        if (next == m_cursor)
            return false;
        m_cursor = next;
        if (m_cursor < m_top)
            m_top = m_cursor;
        else if (m_cursor >= m_top + kRows)
            m_top = m_cursor - kRows + 1;
        return true;
    }
    // Scrolls by rows without moving the cursor, false at an end.
    bool scroll(int rows)
    {
        int next = std::clamp(m_top + rows, 0, maxTop());
        if (next == m_top)
            return false;
        m_top = next;
        return true;
    }
    // A row a touch picked, which takes the cursor. False for one that isn't there.
    bool pick(int row)
    {
        if (row < 0 || row >= m_count)
            return false;
        m_cursor = row;
        return true;
    }
    // Where the scroll indicator's thumb starts and how long it is, as parts of the track. The
    // whole track when everything fits.
    float thumbStart() const { return m_count > kRows ? static_cast<float>(m_top) / m_count : 0; }
    float thumbLength() const { return m_count > kRows ? static_cast<float>(kRows) / m_count : 1; }

private:
    int m_count { 0 };
    int m_cursor { -1 };
    int m_top { 0 };
};

} // namespace BiscottiWeb
