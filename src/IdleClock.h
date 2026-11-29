// The texts the screensaver's clock shows: the time as 11:12 a.m. and the date after its weekday,
// from the console's offset and region. Plain C++ so the Mac checks run it.

#pragma once

#include "StartClock.h"

#include <string>

namespace BiscottiWeb {

struct IdleClockText {
    std::string time, date;
};

// The start page's clock texts joined for one screen: 11:12 a.m. and Sat 08/25/2012. The offset is
// the console's clock zone, which carries daylight saving. The format is the start page's.
inline IdleClockText idleClockText(long long utcSeconds, int offsetMinutes, const StartClockFormat& format)
{
    StartClockText text = startClockText(utcSeconds, offsetMinutes, format);
    // A pack's weekday can carry parentheses, like (Sat), or a comma after it, like Lun.,
    std::string week = text.week;
    if (week.size() > 2 && week.front() == '(' && week.back() == ')')
        week = week.substr(1, week.size() - 2);
    else if (!week.empty() && week.back() == ',')
        week.pop_back();
    return { text.ampm.empty() ? text.time : text.time + " " + text.ampm, week + " " + text.date };
}

} // namespace BiscottiWeb
