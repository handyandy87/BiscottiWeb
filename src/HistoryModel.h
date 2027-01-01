// What the history list is made of, in plain C++ so the Mac checks run it: which addresses are kept and
// how a kept one is written, and the rows the screen shows, the entries grouped by the day they were
// visited with a heading for each day.

#pragma once

#include "OwnText.h"

#include "Messages.h"

#include "StartClock.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

namespace BiscottiWeb {

// The console browser keeps no history list, so it has no limit to match. 1000 pages, the oldest dropped,
// keeps the file small enough to read at the start and write on a load.
constexpr size_t kHistoryMax = 1000;
// Longest address and title kept, in bytes. A longer address isn't kept at all.
constexpr size_t kHistoryUrlMax = 2048;
constexpr size_t kHistoryTitleMax = 200;

struct HistoryEntry {
    std::string url;
    std::string title;
    // Seconds since 1970, the last time the page finished loading.
    int64_t time { 0 };

    bool operator==(const HistoryEntry&) const = default;
};

namespace history_detail {

inline std::string lower(std::string text)
{
    for (char& character : text) {
        if (character >= 'A' && character <= 'Z')
            character = static_cast<char>(character - 'A' + 'a');
    }
    return text;
}

inline bool contains(const std::string& text, const char* part)
{
    return text.find(part) != std::string::npos;
}

// A url cut at its pieces: scheme, userinfo, host with its port, path, query and fragment, each without the
// mark that starts it. ok is false for anything that isn't scheme://host.
struct Parts {
    bool ok { false };
    std::string scheme, userinfo, host, path, query, fragment;
    bool hasQuery { false };
    bool hasFragment { false };
};

inline Parts split(const std::string& url)
{
    Parts parts;
    size_t colon = url.find("://");
    if (colon == std::string::npos || colon == 0)
        return parts;
    parts.scheme = lower(url.substr(0, colon));
    size_t at = colon + 3;
    size_t end = url.find_first_of("/?#", at);
    std::string authority = url.substr(at, end == std::string::npos ? std::string::npos : end - at);
    size_t atSign = authority.rfind('@');
    if (atSign != std::string::npos) {
        parts.userinfo = authority.substr(0, atSign);
        authority.erase(0, atSign + 1);
    }
    parts.host = lower(authority);
    if (parts.host.empty())
        return parts;
    std::string rest = end == std::string::npos ? std::string() : url.substr(end);
    size_t hash = rest.find('#');
    if (hash != std::string::npos) {
        parts.fragment = rest.substr(hash + 1);
        parts.hasFragment = true;
        rest.erase(hash);
    }
    size_t mark = rest.find('?');
    if (mark != std::string::npos) {
        parts.query = rest.substr(mark + 1);
        parts.hasQuery = true;
        rest.erase(mark);
    }
    parts.path = rest;
    parts.ok = true;
    return parts;
}

// The sign-in hosts' first labels. A host whose name has login or signin in it counts too.
inline bool signInHost(const std::string& host)
{
    static const char* const labels[] = { "login", "logon", "signin", "sign-in", "accounts", "account", "auth", "sso", "id", "oauth",
        "passport", "identity", "secure", "idp", "sts", "adfs", "myaccount" };
    std::string first = host.substr(0, host.find('.'));
    for (const char* label : labels) {
        if (first == label)
            return true;
    }
    return contains(host, "login") || contains(host, "signin");
}

inline bool signInPath(const std::string& path)
{
    std::string lowered = lower(path);
    for (const char* part : { "login", "logon", "signin", "sign-in", "sign_in", "oauth", "password", "passwd", "signup", "sign-up", "register" }) {
        if (contains(lowered, part))
            return true;
    }
    size_t at = 0;
    while (at <= lowered.size()) {
        size_t end = lowered.find('/', at);
        std::string segment = lowered.substr(at, end == std::string::npos ? std::string::npos : end - at);
        for (const char* name : { "auth", "sso", "saml", "authorize", "2fa", "verify" }) {
            if (segment == name)
                return true;
        }
        if (end == std::string::npos)
            break;
        at = end + 1;
    }
    return false;
}

// Query names that carry a credential on any page. _ and - don't count, so access_token,
// access-token and accessToken are one name.
inline bool secretName(const std::string& name)
{
    static const char* const names[] = { "token", "accesstoken", "idtoken", "refreshtoken", "authtoken", "sessiontoken", "csrftoken", "xsrftoken", "code", "password",
        "passwd", "pwd", "pass", "secret", "clientsecret", "sid", "session", "sessionid", "key", "apikey", "auth", "authorization", "signature",
        "sig", "otp", "ticket", "jwt" };
    std::string plain;
    for (char c : lower(name)) {
        if (c != '_' && c != '-')
            plain += c;
    }
    for (const char* each : names) {
        if (plain == each)
            return true;
    }
    return false;
}

// A query name with its %XX escapes and + decoded, so t%6Fken reads as token.
inline std::string decodedName(const std::string& name)
{
    auto hex = [](char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; };
    std::string out;
    for (size_t at = 0; at < name.size(); ++at) {
        if (name[at] == '%' && at + 2 < name.size() && hex(name[at + 1]) >= 0 && hex(name[at + 2]) >= 0) {
            out += static_cast<char>(hex(name[at + 1]) * 16 + hex(name[at + 2]));
            at += 2;
        } else
            out += name[at] == '+' ? ' ' : name[at];
    }
    return out;
}

inline bool secretPair(const std::string& pair)
{
    return secretName(decodedName(pair.substr(0, pair.find('='))));
}

} // namespace history_detail

// A query without its empty pairs and the pairs whose name holds a credential. Tabs and history both
// keep queries through this.
inline std::string historyQueryWithoutSecrets(const std::string& query)
{
    std::string kept;
    size_t at = 0;
    while (at <= query.size()) {
        size_t end = query.find('&', at);
        std::string pair = query.substr(at, end == std::string::npos ? std::string::npos : end - at);
        if (!pair.empty() && !history_detail::secretPair(pair))
            kept += (kept.empty() ? "" : "&") + pair;
        if (end == std::string::npos)
            break;
        at = end + 1;
    }
    return kept;
}

// Text with the value of every name=value whose name holds a credential replaced by ..., for what a
// page prints to the log. A name starts after anything that can't be in one, like ?, & or a space, and
// a quoted value goes up to its closing quote.
inline std::string historyCutSecretValues(const std::string& text)
{
    auto nameChar = [](unsigned char c) { return std::isalnum(c) || c == '_' || c == '-' || c == '.' || c == '%' || c == '+'; };
    std::string out;
    size_t at = 0;
    while (at < text.size()) {
        if (!nameChar(text[at])) {
            out += text[at++];
            continue;
        }
        size_t end = at;
        while (end < text.size() && nameChar(text[end]))
            ++end;
        out.append(text, at, end - at);
        if (end < text.size() && text[end] == '=' && history_detail::secretName(history_detail::decodedName(text.substr(at, end - at)))) {
            out += "=...";
            char quote = end + 1 < text.size() ? text[end + 1] : 0;
            if (quote == '"' || quote == '\'') {
                end = text.find(quote, end + 2);
                end = end == std::string::npos ? text.size() : end + 1;
            } else {
                end = text.find_first_of("&; \t\r\n\"'<>(),`", end);
                if (end == std::string::npos)
                    end = text.size();
            }
        }
        at = end;
    }
    return out;
}

// Whether a page with this address is a sign-in page: its host or its path says so.
inline bool historySignInPage(const std::string& url)
{
    auto parts = history_detail::split(url);
    return parts.ok && (history_detail::signInHost(parts.host) || history_detail::signInPath(parts.path));
}

// The address to keep for a page, empty for one that isn't kept: only http and https pages are. What goes
// in is the address with the user name and password a site address can carry cut out, and the query and
// the fragment cut off a sign-in page's. Elsewhere the query loses the parameters that hold a credential
// and the fragment goes unless it's a route, #/ or #!/ with no = in it.
inline std::string historyStoredUrl(const std::string& url)
{
    using namespace history_detail;
    auto parts = split(url);
    if (!parts.ok || (parts.scheme != "http" && parts.scheme != "https"))
        return { };
    // The address as it was written up to the path, minus the userinfo.
    size_t colon = url.find("://");
    std::string authority = url.substr(colon + 3, url.find_first_of("/?#", colon + 3) - (colon + 3));
    size_t atSign = authority.rfind('@');
    if (atSign != std::string::npos)
        authority.erase(0, atSign + 1);
    std::string out = parts.scheme + "://" + authority + parts.path;
    bool signIn = signInHost(parts.host) || signInPath(parts.path);
    if (!signIn && parts.hasQuery) {
        std::string kept = historyQueryWithoutSecrets(parts.query);
        if (!kept.empty())
            out += "?" + kept;
    }
    if (!signIn && parts.hasFragment) {
        const std::string& fragment = parts.fragment;
        bool route = (fragment.rfind("/", 0) == 0 || fragment.rfind("!/", 0) == 0) && fragment.find('=') == std::string::npos;
        if (route)
            out += "#" + fragment;
    }
    return out.size() > kHistoryUrlMax ? std::string() : out;
}

// Whether a page's title starts with ErrorMessage_TitlePrefix and the browser's error number.
// A page that failed to load is not kept as a visited page.
inline bool historyErrorTitle(const std::string& title)
{
    return title.rfind(stockText("ErrorMessage_TitlePrefix") + "112-", 0) == 0;
}

// What a row says when a page has no title: its host.
inline std::string historyTitle(const HistoryEntry& entry)
{
    if (!entry.title.empty())
        return entry.title;
    auto parts = history_detail::split(entry.url);
    return parts.ok ? parts.host : entry.url;
}

// Days since 1970 of a moment, by the console's clock zone, which is minutes from UTC.
inline int64_t historyDay(int64_t seconds, int offsetMinutes)
{
    int64_t local = seconds + static_cast<int64_t>(offsetMinutes) * 60;
    return local >= 0 ? local / 86400 : -((-local + 86399) / 86400);
}

// A day's heading: Own_History_Today, Own_History_Yesterday, then the date the way the start page's
// clock writes it. A day that hasn't come yet, for a clock set back, reads as a date.
inline std::string historyDayLabel(int64_t day, int64_t today, const StartClockFormat& format)
{
    if (day == today)
        return ownText("Own_History_Today");
    if (day == today - 1)
        return ownText("Own_History_Yesterday");
    return startClockText(day * 86400 + 43200, 0, format).date;
}

// One line of the list: a day's heading with its text as the label, or an entry, which is an index into the
// entries given, with its title as the label and its address.
struct HistoryRow {
    bool heading { false };
    int entry { -1 };
    std::string label;
    std::string url;

    bool operator==(const HistoryRow&) const = default;
};

// The entries, newest first as the store keeps them, as rows with a heading before each day's. A clock set
// back can leave entries out of order, and one that is gets a heading of its own, so each heading is
// followed by its own day only.
inline std::vector<HistoryRow> historyRows(const std::vector<HistoryEntry>& entries, int64_t now, int offsetMinutes, const StartClockFormat& format)
{
    std::vector<HistoryRow> rows;
    int64_t today = historyDay(now, offsetMinutes);
    int64_t shown = 0;
    bool any = false;
    for (size_t index = 0; index < entries.size(); ++index) {
        int64_t day = historyDay(entries[index].time, offsetMinutes);
        if (!any || day != shown) {
            rows.push_back({ true, -1, historyDayLabel(day, today, format), std::string() });
            shown = day;
            any = true;
        }
        rows.push_back({ false, static_cast<int>(index), historyTitle(entries[index]), entries[index].url });
    }
    return rows;
}

// How far down the list a row starts, and how tall the list is, with the heights each kind of row has.
constexpr float kHistoryRowHeight = 70;
constexpr float kHistoryHeadingHeight = 46;

struct HistoryLayout {
    std::vector<float> top;
    float height { 0 };
};

inline HistoryLayout historyLayout(const std::vector<HistoryRow>& rows)
{
    HistoryLayout layout;
    for (const auto& row : rows) {
        layout.top.push_back(layout.height);
        layout.height += row.heading ? kHistoryHeadingHeight : kHistoryRowHeight;
    }
    return layout;
}

// The row at y down the list, -1 for none.
inline int historyRowAt(const HistoryLayout& layout, float y)
{
    if (y < 0 || y >= layout.height)
        return -1;
    auto after = std::upper_bound(layout.top.begin(), layout.top.end(), y);
    return static_cast<int>(after - layout.top.begin()) - 1;
}

// The scroll that shows a row whole in a view viewport tall, from where it is now.
inline float historyScrollTo(const HistoryLayout& layout, const std::vector<HistoryRow>& rows, int row, float scroll, float viewport)
{
    if (row < 0 || row >= static_cast<int>(rows.size()))
        return scroll;
    float top = layout.top[row];
    float bottom = top + (rows[row].heading ? kHistoryHeadingHeight : kHistoryRowHeight);
    if (top < scroll)
        scroll = top;
    else if (bottom > scroll + viewport)
        scroll = bottom - viewport;
    return std::max(0.0f, std::min(scroll, std::max(0.0f, layout.height - viewport)));
}

// The entry row next to a row going up or down, skipping headings, or -1 at the end.
inline int historyStep(const std::vector<HistoryRow>& rows, int from, int direction)
{
    for (int at = from + direction; at >= 0 && at < static_cast<int>(rows.size()); at += direction) {
        if (!rows[at].heading)
            return at;
    }
    return -1;
}

// Whether a row's middle is in a view viewport tall at scroll.
inline bool historyRowShown(const HistoryLayout& layout, const std::vector<HistoryRow>& rows, int row, float scroll, float viewport)
{
    if (row < 0 || row >= static_cast<int>(rows.size()))
        return false;
    float middle = layout.top[row] + (rows[row].heading ? kHistoryHeadingHeight : kHistoryRowHeight) / 2;
    return middle >= scroll && middle < scroll + viewport;
}

// The cursor a D-pad press starts from: the one on screen where it is, else the first entry row
// showing, which a drag or the stick left it away from. -1 with no entry row to take.
inline int historyCursorShown(const HistoryLayout& layout, const std::vector<HistoryRow>& rows, int cursor, float scroll, float viewport)
{
    if (historyRowShown(layout, rows, cursor, scroll, viewport) && !rows[cursor].heading)
        return cursor;
    for (int at = 0; at < static_cast<int>(rows.size()); ++at) {
        if (!rows[at].heading && historyRowShown(layout, rows, at, scroll, viewport))
            return at;
    }
    return -1;
}

} // namespace BiscottiWeb
