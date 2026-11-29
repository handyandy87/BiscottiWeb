// The clock texts the shell writes into the start page: the date, weekday and time in the pack's
// formats, 12 hour with a.m. or p.m. only on a US console in English, at the console's offset
// from UTC.

#include "../src/StartClock.h"
#include "StockMessages.h"

#include <cstdio>

using namespace BiscottiWeb;

static int failures = 0;

static void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("start-clock-test: failed: %s\n", what);
        ++failures;
    }
}

int main()
{
    if (!loadStockMessages())
        return 0;
    // 2012-08-25 16:12:30 UTC, a Saturday.
    const long long base = 1345911150;
    check(StartClockFormat::twelveHourFor("en", "US") && !StartClockFormat::twelveHourFor("en", "EU")
            && !StartClockFormat::twelveHourFor("fr", "US") && !StartClockFormat::twelveHourFor("en", "JP"),
        "12 hour only on a US console in English");
    StartClockFormat us = StartClockFormat::fromPack(true);
    auto text = startClockText(base, -300, us);
    check(text.date == "08/25/2012" && text.week == "(Sat)" && text.time == "11:12" && text.ampm == "a.m.", "US English at UTC-5");
    check(startClockText(base - 16 * 3600 - 12 * 60 - 30, 0, us).time == "12:00", "midnight reads 12:00 a.m.");
    auto noon = startClockText(base - 4 * 3600 - 12 * 60 - 30, 0, us);
    check(noon.ampm == "p.m." && noon.time == "12:00", "noon reads 12:00 p.m.");
    auto page = startClockFill("<div id=\"page\"><span id=\"date\"></span><span id=\"week\"></span><div id=\"time\"></div><div id=\"ampm\"></div></div>", text, true);
    check(page == "<div id=\"page\"><span id=\"date\">08/25/2012</span><span id=\"week\">(Sat)</span><div id=\"time\">11:12</div><div id=\"ampm\">a.m.</div></div>",
        "the texts land in the four elements");
    std::string script = startClockScript(-300, us);
    check(script.find("offset: -300") != std::string::npos && script.find("date: \"%0M/%0d/%Y\"") != std::string::npos
            && script.find("\"(Sat)\"]") != std::string::npos && script.find("twelveHour: true") != std::string::npos,
        "script carries the offset and the formats");

    if (loadStockMessages("EU_German")) {
        StartClockFormat de = StartClockFormat::fromPack(false);
        auto german = startClockText(base, 120, de);
        check(german.date == "25.08.2012" && german.week == "(Sa)" && german.time == "18:12" && german.ampm.empty(), "German at UTC+2, 24 hour");
        auto fill = startClockFill("<div id=\"page\"><div id=\"ampm\"></div></div>", german, false);
        check(fill == "<div id=\"page\" class=\"hours24\"><div id=\"ampm\"></div></div>", "a 24 hour clock gets the 24 hour layout");
        check(startClockScript(0, de).find("twelveHour: false") != std::string::npos, "script says 24 hour");
    }
    if (loadStockMessages("JP_Japanese")) {
        auto japanese = startClockText(base, 540, StartClockFormat::fromPack(false));
        check(japanese.date == "2012/08/26" && japanese.week == "(\xe6\x97\xa5)" && japanese.time == "01:12", "Japanese crosses midnight");
    }
    if (loadStockMessages("EU_Dutch")) {
        auto dutch = startClockText(base, 120, StartClockFormat::fromPack(false));
        check(dutch.date == "25-08-2012" && dutch.week == "Za", "Dutch");
    }
    check(clockText("%0d/%0M/%0Y", true, 812, 8, 5, 0, 0, 0) == "05/08/0812", "%0Y pads the year to four");
    check(clockText("%H:%0M:%0S 100%", false, 0, 0, 0, 7, 5, 9) == "7:05:09 100%", "a % that isn't a field stays");
    if (!failures)
        std::printf("start-clock-test: ok\n");
    return failures ? 1 : 0;
}
