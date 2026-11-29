// The lists Block Ads downloads: EasyList, and EasyPrivacy with Also Block Trackers, from
// easylist.to. Each one comes down whole, is checked, has its element hiding rules taken out (the
// engine's filter only blocks requests) and is kept as adblock/<name>.txt. adblock.txt is the ones
// turned on, one after the other, which is what the engine reads. adblock/lists.txt keeps what the
// next check needs: each list's ETag, Last-Modified, when it was fetched and how long it's good for.
//
// Plain C++, no console calls, so the Mac tests take all of it.

#pragma once

#include "OwnText.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>
#include <vector>

namespace BiscottiWeb {

struct AdListSource {
    // The file name under adblock/ and the key in lists.txt.
    const char* name;
    // What Settings and the log call it.
    const char* title;
    const char* url;
    // The environment switch that points it somewhere else, for testing.
    const char* urlSwitch;
};

inline constexpr AdListSource kEasyList { "easylist", "EasyList", "https://easylist.to/easylist/easylist.txt", "BISCOTTI_WEB_ADBLOCK_URL" };
inline constexpr AdListSource kEasyPrivacy { "easyprivacy", "EasyPrivacy", "https://easylist.to/easylist/easyprivacy.txt",
    "BISCOTTI_WEB_ADBLOCK_URL2" };

// The folder under Biscotti Web's own the downloaded lists go in.
constexpr const char* kAdListFolder = "adblock";
constexpr const char* kAdListMetaName = "lists.txt";
// A download bigger than this is refused. EasyList is about 2.1 MB and EasyPrivacy 1.5 MB.
constexpr uint64_t kAdListDownloadMaxBytes = 8 * 1024 * 1024;
constexpr long kAdListConnectSeconds = 15;
constexpr long kAdListStallSeconds = 20;
constexpr long kAdListTotalSeconds = 180;
// How long a list is good for when it doesn't say, as EasyList's own header does.
constexpr int64_t kAdListDefaultExpires = 4 * 24 * 3600;

// Whether text starts the way an Adblock Plus list does: "[Adblock Plus" or "! Title:" on its first
// line, after any byte order mark.
inline bool startsLikeAdList(const std::string& text)
{
    size_t at = text.compare(0, 3, "\xEF\xBB\xBF") ? 0 : 3;
    return !text.compare(at, 13, "[Adblock Plus") || !text.compare(at, 8, "! Title:");
}

// A rule the engine's filter can't use: element hiding (##, #@#, #?#) and snippets or styles
// (#$#, #%#). They block nothing on the network.
inline bool cosmeticRule(const std::string& line)
{
    size_t hash = line.find('#');
    while (hash != std::string::npos && hash + 1 < line.size()) {
        char next = line[hash + 1];
        if (next == '#' || ((next == '@' || next == '?' || next == '$' || next == '%') && hash + 2 < line.size() && line[hash + 2] == '#'))
            return true;
        hash = line.find('#', hash + 1);
    }
    return false;
}

struct AdListHeader {
    std::string title;
    std::string version;
    // Seconds, from "! Expires: 4 days" or "12 hours"; kAdListDefaultExpires without one.
    int64_t expires { kAdListDefaultExpires };
    unsigned rules { 0 };
};

// "! Expires: 4 days (update frequency)" in seconds, 0 for a line it can't read.
inline int64_t adListExpiresSeconds(const std::string& value)
{
    char* end = nullptr;
    long count = strtol(value.c_str(), &end, 10);
    if (count <= 0 || end == value.c_str())
        return 0;
    while (*end == ' ')
        ++end;
    if (!strncmp(end, "hour", 4))
        return count * 3600;
    if (!strncmp(end, "day", 3))
        return count * 24 * 3600;
    return 0;
}

// Calls line for each line of text, without its line end.
template<typename Each>
inline void eachAdListLine(const std::string& text, Each&& line)
{
    size_t at = 0;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos)
            end = text.size();
        size_t stop = end;
        if (stop > at && text[stop - 1] == '\r')
            --stop;
        line(text.substr(at, stop - at));
        at = end + 1;
    }
}

// The list with only what the engine uses: the comment lines before the first rule (title,
// version, expiry and license), then every network rule. dropped counts the element hiding rules
// left out, header.rules the rules kept.
inline std::string networkRulesOnly(const std::string& text, AdListHeader& header, unsigned& dropped)
{
    std::string out;
    out.reserve(text.size());
    dropped = 0;
    header = { };
    bool inHeader = true;
    eachAdListLine(text, [&](std::string line) {
        while (!line.empty() && (line.back() == ' ' || line.back() == '\t'))
            line.pop_back();
        if (line.empty())
            return;
        if (line[0] == '!' || line[0] == '[') {
            if (!inHeader)
                return;
            auto value = [&](const char* key) -> const char* {
                size_t length = strlen(key);
                return !line.compare(0, length, key) ? line.c_str() + length : nullptr;
            };
            if (const char* title = value("! Title: "))
                header.title = title;
            else if (const char* version = value("! Version: "))
                header.version = version;
            else if (const char* expires = value("! Expires: ")) {
                if (int64_t seconds = adListExpiresSeconds(expires))
                    header.expires = seconds;
            }
            out += line;
            out += '\n';
            return;
        }
        inHeader = false;
        if (cosmeticRule(line)) {
            ++dropped;
            return;
        }
        ++header.rules;
        out += line;
        out += '\n';
    });
    return out;
}

// What lists.txt keeps for one list.
struct AdListMeta {
    std::string name;
    std::string etag;
    std::string lastModified;
    // When it was last fetched or found unchanged, in seconds since 1970.
    int64_t checked { 0 };
    int64_t expires { kAdListDefaultExpires };
    unsigned rules { 0 };
    std::string title;
    std::string version;
};

// One list a line, its fields split by tabs, in AdListMeta's order.
inline std::vector<AdListMeta> parseAdListMeta(const std::string& text)
{
    std::vector<AdListMeta> lists;
    eachAdListLine(text, [&](const std::string& line) {
        std::vector<std::string> fields;
        size_t at = 0;
        while (true) {
            size_t tab = line.find('\t', at);
            fields.push_back(line.substr(at, tab == std::string::npos ? std::string::npos : tab - at));
            if (tab == std::string::npos)
                break;
            at = tab + 1;
        }
        if (fields.size() < 8 || fields[0].empty())
            return;
        AdListMeta meta;
        meta.name = fields[0];
        meta.etag = fields[1];
        meta.lastModified = fields[2];
        meta.checked = strtoll(fields[3].c_str(), nullptr, 10);
        meta.expires = strtoll(fields[4].c_str(), nullptr, 10);
        if (meta.expires <= 0)
            meta.expires = kAdListDefaultExpires;
        meta.rules = static_cast<unsigned>(strtoul(fields[5].c_str(), nullptr, 10));
        meta.title = fields[6];
        meta.version = fields[7];
        lists.push_back(meta);
    });
    return lists;
}

inline std::string adListMetaText(const std::vector<AdListMeta>& lists)
{
    std::string out;
    auto clean = [](std::string field) {
        for (char& c : field) {
            if (c == '\t' || c == '\n' || c == '\r')
                c = ' ';
        }
        return field;
    };
    for (const auto& meta : lists) {
        out += clean(meta.name) + '\t' + clean(meta.etag) + '\t' + clean(meta.lastModified) + '\t' + std::to_string(meta.checked) + '\t'
            + std::to_string(meta.expires) + '\t' + std::to_string(meta.rules) + '\t' + clean(meta.title) + '\t' + clean(meta.version) + '\n';
    }
    return out;
}

inline const AdListMeta* findAdListMeta(const std::vector<AdListMeta>& lists, const char* name)
{
    for (const auto& meta : lists) {
        if (meta.name == name)
            return &meta;
    }
    return nullptr;
}

inline void putAdListMeta(std::vector<AdListMeta>& lists, const AdListMeta& meta)
{
    for (auto& existing : lists) {
        if (existing.name == meta.name) {
            existing = meta;
            return;
        }
    }
    lists.push_back(meta);
}

// Whether a list checked at checked, good for expires seconds, is due a check at now.
inline bool adListStale(const AdListMeta& meta, int64_t now)
{
    return now < meta.checked || now - meta.checked >= meta.expires;
}

// How a download ended.
enum class AdListResult {
    // A new list, saved.
    Updated,
    // 304: the one on the card is current.
    Unchanged,
    // Nothing answered, the connection broke, or a status other than 200 and 304.
    Unreachable,
    // The answer didn't start like a filter list, or had no rules in it.
    NotAList,
    // Over kAdListDownloadMaxBytes.
    TooBig,
    // It came down but couldn't be saved.
    SaveFailed,
    // Back, or Block Ads turned off, while it ran.
    Canceled,
};

// The status line's host for an error, from the list's address.
inline std::string adListHost(const std::string& url)
{
    size_t scheme = url.find("://");
    size_t start = scheme == std::string::npos ? 0 : scheme + 3;
    size_t end = url.find_first_of("/:?#", start);
    return url.substr(start, end == std::string::npos ? std::string::npos : end - start);
}

inline std::string adListError(AdListResult result, const std::string& url)
{
    switch (result) {
    case AdListResult::Unreachable:
        return ownText("Own_AdList_Unreachable", { adListHost(url) });
    case AdListResult::NotAList:
        return ownText("Own_AdList_InvalidDownload");
    case AdListResult::TooBig:
        return ownText("Own_AdList_TooBig");
    case AdListResult::SaveFailed:
        return ownText("Own_AdList_SaveFailed");
    case AdListResult::Canceled:
        return ownText("Own_AdList_Canceled");
    case AdListResult::Updated:
    case AdListResult::Unchanged:
        break;
    }
    return { };
}

// 2.4 MB as "2.4".
inline std::string adListMegabytes(uint64_t bytes)
{
    char text[32];
    snprintf(text, sizeof(text), "%.1f", static_cast<double>(bytes) / (1000 * 1000));
    return text;
}

// "1,234".
inline std::string adListCount(unsigned count)
{
    std::string digits = std::to_string(count);
    for (int at = static_cast<int>(digits.size()) - 3; at > 0; at -= 3)
        digits.insert(static_cast<size_t>(at), ",");
    return digits;
}

// The UTC date through Own_Date_MonthDay.
inline std::string adListDate(int64_t when)
{
    static const char* const months[] = {
        "Own_Date_Jan", "Own_Date_Feb", "Own_Date_Mar", "Own_Date_Apr",
        "Own_Date_May", "Own_Date_Jun", "Own_Date_Jul", "Own_Date_Aug",
        "Own_Date_Sep", "Own_Date_Oct", "Own_Date_Nov", "Own_Date_Dec",
    };
    time_t seconds = static_cast<time_t>(when);
    struct tm parts { };
    if (!gmtime_r(&seconds, &parts))
        return { };
    return ownText("Own_Date_MonthDay", { ownText(months[parts.tm_mon % 12]), std::to_string(parts.tm_mday) });
}

// What the Ad Blocking group's status line has to go on.
struct AdListStatus {
    // A download running: its list's title and the bytes so far, total 0 when the server didn't say.
    bool downloading { false };
    std::string downloadingTitle;
    uint64_t received { 0 };
    uint64_t total { 0 };
    // The last download's error line, empty after one that worked.
    std::string error;
    // The lists in adblock.txt, from lists.txt, empty for none.
    std::vector<AdListMeta> lists;
    // adblock.txt is there but Biscotti Web didn't download it: the user's own list.
    bool ownList { false };
};

inline std::string adListStatusLine(const AdListStatus& status)
{
    if (status.downloading) {
        return status.total ? ownText("Own_AdList_DownloadTotal", { status.downloadingTitle,
                                  adListMegabytes(status.received), adListMegabytes(status.total) })
                            : ownText("Own_AdList_Download", { status.downloadingTitle, adListMegabytes(status.received) });
    }
    if (!status.error.empty())
        return status.error;
    if (status.ownList)
        return ownText("Own_AdList_OwnList");
    if (status.lists.empty())
        return ownText("Own_AdList_None");
    std::string names;
    unsigned rules = 0;
    int64_t newest = 0;
    for (size_t at = 0; at < status.lists.size(); ++at) {
        const auto& meta = status.lists[at];
        std::string name = meta.title.empty() ? meta.name : meta.title;
        names = at ? ownText("Own_AdList_JoinNames", { names, name }) : name;
        rules += meta.rules;
        newest = std::max(newest, meta.checked);
    }
    return ownText(status.lists.size() > 1 ? "Own_AdList_ListsUpdated" : "Own_AdList_ListUpdated",
        { names, adListDate(newest), adListCount(rules) });
}

// What turning Block Ads on does.
enum class AdBlockStart {
    // A list is there and current: on at once.
    Enable,
    // A list is there but due a check: on at once, and a check in the background.
    EnableAndRefresh,
    // No list: download first, on once it's parsed.
    Download,
    // The user's own adblock.txt: on at once, and never downloaded over without Update List.
    EnableOwn,
};

// haveList: adblock.txt can be used. downloaded: lists.txt has EasyList in it. refreshedThisStart:
// a background check already ran since Biscotti Web started.
inline AdBlockStart adBlockStart(bool haveList, const AdListMeta* easyList, int64_t now, bool refreshedThisStart)
{
    if (!haveList)
        return AdBlockStart::Download;
    if (!easyList)
        return AdBlockStart::EnableOwn;
    if (!refreshedThisStart && adListStale(*easyList, now))
        return AdBlockStart::EnableAndRefresh;
    return AdBlockStart::Enable;
}

// Whether a start checks the lists in the background once the link is up: Block Ads wanted and a
// list past its expiry, or wanted with no list to use, as after a first download that was cut short.
// listMissing: no adblock.txt at all. One that can't be used and wasn't downloaded is the user's
// own, and isn't downloaded over.
inline bool adBlockStartCheck(bool wanted, bool haveList, bool listMissing, const AdListMeta* easyList, int64_t now)
{
    if (!wanted)
        return false;
    if (!haveList)
        return listMissing || easyList;
    return adBlockStart(true, easyList, now, false) == AdBlockStart::EnableAndRefresh;
}

// The group's rows, top to bottom, which is the order touches and the scroll meet them in.
enum class AdBlockRow {
    BlockAds,
    UpdateList,
    BlockTrackers,
};

inline constexpr AdBlockRow kAdBlockRows[] = { AdBlockRow::BlockAds, AdBlockRow::UpdateList, AdBlockRow::BlockTrackers };

// Whether each row can be used. Update List and Also Block Trackers work with Block Ads on and
// nothing downloading.
inline bool adBlockRowUsable(AdBlockRow row, bool blockAds, bool downloading, bool switchDecides)
{
    switch (row) {
    case AdBlockRow::BlockAds:
        return !switchDecides;
    case AdBlockRow::UpdateList:
        return blockAds && !downloading;
    case AdBlockRow::BlockTrackers:
        return blockAds && !downloading && !switchDecides;
    }
    return false;
}

// The note under Also Block Trackers: the lists' credit.
constexpr const char* kAdListCredit = "Own_AdList_Credit";

} // namespace BiscottiWeb
