// Mac checks of StartPageSounds.h and StartClock.h: the sound each logged finger event makes on a
// favorite and on the fold arrow, and the script that carries the console's offset and date order.
#include "../src/StartClock.h"
#include "../src/StartPageSounds.h"

#include <cstdio>
#include <string>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

static StartPageSound say(StartPageSounds& sounds, const char* what)
{
    return sounds.handle(std::string(StartPageSounds::kPrefix) + what);
}

static void favoriteTap()
{
    StartPageSounds sounds;
    CHECK(say(sounds, "down favorite") == StartPageSound::Down);
    CHECK(say(sounds, "up on") == StartPageSound::FavoriteGo);
    // The lift ended the touch, so a second one alone makes nothing.
    CHECK(say(sounds, "up on") == StartPageSound::None);
}

static void arrowTap()
{
    StartPageSounds sounds;
    CHECK(say(sounds, "down arrow") == StartPageSound::Down);
    CHECK(say(sounds, "up on") == StartPageSound::ArrowGo);
}

static void slidOff()
{
    StartPageSounds sounds;
    CHECK(say(sounds, "down favorite") == StartPageSound::Down);
    CHECK(say(sounds, "off") == StartPageSound::Cancel);
    // One Cancel to the touch: lifting off the row says nothing more.
    CHECK(say(sounds, "up off") == StartPageSound::None);

    CHECK(say(sounds, "down arrow") == StartPageSound::Down);
    CHECK(say(sounds, "up off") == StartPageSound::Cancel);
}

static void notOurs()
{
    StartPageSounds sounds;
    CHECK(sounds.handle("start page: back on the start page") == StartPageSound::None);
    CHECK(!StartPageSounds::isSoundLine("start page: Manual tapped"));
    CHECK(StartPageSounds::isSoundLine("start page sound: down favorite"));
    CHECK(say(sounds, "up on") == StartPageSound::None);
    CHECK(say(sounds, "off") == StartPageSound::None);
    CHECK(say(sounds, "down nothing") == StartPageSound::None);
}

static void clockScript()
{
    StartClockFormat format;
    format.date = "%0M/%0d/%Y";
    format.time = "%0H:%0M";
    for (int day = 0; day < 7; ++day)
        format.weeks[day] = "d" + std::to_string(day);
    format.twelveHour = true;
    CHECK(startClockScript(-300, format) == "<script>var consoleClock = { offset: -300, date: \"%0M/%0d/%Y\", time: \"%0H:%0M\", weeks: [\"d0\", \"d1\", \"d2\", \"d3\", \"d4\", \"d5\", \"d6\"], twelveHour: true };</script>");
    format.weeks[0] = "\"</script>";
    format.twelveHour = false;
    CHECK(startClockScript(60, format).find("[\"\\\"\\u003c/script>\", ") != std::string::npos);
    CHECK(startClockScript(60, format).find("twelveHour: false") != std::string::npos);
}

int main()
{
    favoriteTap();
    arrowTap();
    slidOff();
    notOurs();
    clockScript();
    if (failures) {
        std::printf("start-page-sounds-test: %d failed\n", failures);
        return 1;
    }
    std::printf("start-page-sounds-test: ok\n");
    return 0;
}
