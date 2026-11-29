// The clock the start page, the screensaver and the history headings show: the date and time in the
// message pack's formats at the console's offset from UTC. Plain C++ so the Mac checks run it.

#pragma once

#include "Messages.h"

#include <cstdio>
#include <ctime>
#include <string>
#include <utility>

namespace BiscottiWeb {

// The formats from the pack: PageInfo_YearMonthDay for the date, StartPage_Date_HourMinute for the
// time, and StartPage_Date_WeekSun through StartPage_Date_WeekSat. A 12 hour clock adds a.m. or
// p.m.
struct StartClockFormat {
    std::string date, time;
    std::string weeks[7];
    bool twelveHour { false };

    // The stock browser only shows a 12 hour clock on a US console in English.
    static bool twelveHourFor(const std::string& language, const std::string& region) { return language == "en" && region == "US"; }

    static StartClockFormat fromPack(bool twelveHour)
    {
        static const char* const weeks[] = {
            "StartPage_Date_WeekSun", "StartPage_Date_WeekMon", "StartPage_Date_WeekTue", "StartPage_Date_WeekWed",
            "StartPage_Date_WeekThu", "StartPage_Date_WeekFri", "StartPage_Date_WeekSat",
        };
        StartClockFormat format;
        format.date = stockText("PageInfo_YearMonthDay");
        format.time = stockText("StartPage_Date_HourMinute");
        for (int day = 0; day < 7; ++day)
            format.weeks[day] = stockText(weeks[day]);
        format.twelveHour = twelveHour;
        return format;
    }

    // The one the app reads, set when the packs load.
    static StartClockFormat& active()
    {
        static StartClockFormat format;
        return format;
    }
};

// A pack's date or time format filled in. %Y is the year, %0d the day, %H the hour and %0S the
// second. %0M is the month in a date and the minute in a time. A 0 pads to two digits, or four for
// the year.
inline std::string clockText(const std::string& format, bool date, int year, int month, int day, int hour, int minute, int second)
{
    std::string out;
    for (size_t at = 0; at < format.size(); ++at) {
        if (format[at] != '%' || at + 1 >= format.size()) {
            out += format[at];
            continue;
        }
        size_t spec = at + 1;
        bool zeros = format[spec] == '0';
        if (zeros && spec + 1 < format.size())
            ++spec;
        int value = -1, width = zeros ? 2 : 1;
        switch (format[spec]) {
        case 'Y': value = year; width = zeros ? 4 : 1; break;
        case 'M': value = date ? month : minute; break;
        case 'd': value = day; break;
        case 'H': value = hour; break;
        case 'S': value = second; break;
        }
        if (value < 0) {
            out += format[at];
            continue;
        }
        char digits[16];
        snprintf(digits, sizeof digits, "%0*d", width, value);
        out += digits;
        at = spec;
    }
    return out;
}

inline std::string startClockScript(int offsetMinutes, const StartClockFormat& format)
{
    auto quoted = [](const std::string& text) {
        std::string out = "\"";
        for (char c : text) {
            if (c == '"' || c == '\\')
                out += '\\';
            if (c == '<')
                out += "\\u003c";
            else
                out += c;
        }
        return out + "\"";
    };
    std::string weeks;
    for (const std::string& week : format.weeks)
        weeks += (weeks.empty() ? "" : ", ") + quoted(week);
    return "<script>var consoleClock = { offset: " + std::to_string(offsetMinutes) + ", date: " + quoted(format.date) + ", time: " + quoted(format.time)
        + ", weeks: [" + weeks + "], twelveHour: " + (format.twelveHour ? "true" : "false") + " };</script>";
}

// The four texts the page shows for a moment in time: 08/25/2012, (Sat), 11:12, a.m. The last is
// empty on a 24 hour clock. The shell writes them into the page so the clock is there before the
// page's own script runs, and the script takes over from there.
struct StartClockText {
    std::string date, week, time, ampm;
};

inline StartClockText startClockText(long long utcSeconds, int offsetMinutes, const StartClockFormat& format)
{
    time_t shifted = static_cast<time_t>(utcSeconds + static_cast<long long>(offsetMinutes) * 60);
    struct tm parts {};
    gmtime_r(&shifted, &parts);
    int year = parts.tm_year + 1900, month = parts.tm_mon + 1;
    StartClockText text;
    text.date = clockText(format.date, true, year, month, parts.tm_mday, 0, 0, 0);
    text.week = format.weeks[parts.tm_wday % 7];
    int hour = format.twelveHour ? (parts.tm_hour % 12 ? parts.tm_hour % 12 : 12) : parts.tm_hour;
    text.time = clockText(format.time, false, 0, 0, 0, hour, parts.tm_min, parts.tm_sec);
    if (format.twelveHour)
        text.ampm = parts.tm_hour < 12 ? "a.m." : "p.m.";
    return text;
}

// The page with those texts inside its four empty clock elements, and the 24 hour layout on the
// page when the clock is one.
inline std::string startClockFill(std::string page, const StartClockText& text, bool twelveHour)
{
    const std::pair<const char*, const std::string*> fields[] = {
        { "id=\"date\"></span>", &text.date }, { "id=\"week\"></span>", &text.week },
        { "id=\"time\"></div>", &text.time }, { "id=\"ampm\"></div>", &text.ampm },
    };
    for (const auto& field : fields) {
        std::string marker = field.first;
        if (size_t at = page.find(marker); at != std::string::npos)
            page.insert(at + marker.find('>') + 1, *field.second);
    }
    const std::string body = "<div id=\"page\"";
    if (!twelveHour) {
        if (size_t at = page.find(body); at != std::string::npos)
            page.insert(at + body.size(), " class=\"hours24\"");
    }
    return page;
}

} // namespace BiscottiWeb
