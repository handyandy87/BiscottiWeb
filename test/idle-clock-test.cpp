// Mac checks for Biscotti Web's screensaver: the 30 minute default and its switches, the manager on
// a made-up clock with the browser's two kinds of player (inline and full screen), what wakes it,
// and the texts the clock shows. make idle-clock-test runs it.

#include "Idle.h"
#include "IdleClock.h"
#include "StockMessages.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace Present;
using State = IdlePlayer::State;

static int failures = 0;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

namespace {

constexpr double kThirtyMinutes = 1800 * 1000.0;

struct Rig {
    double now { 0 };
    std::vector<IdlePlayer> players;
    std::vector<std::string> lines;
    bool progress { true };
    IdleManager manager;

    Rig()
        : manager(IdleSettings::read(true, [](const char*) -> const char* { return nullptr; }, 1800), hooks(), 3)
    {
    }

    IdleManager::Hooks hooks()
    {
        IdleManager::Hooks hooks;
        hooks.now = [this] { return now; };
        hooks.log = [this](const std::string& line) { lines.push_back(line); };
        hooks.players = [this] { return players; };
        return hooks;
    }

    void run(double ms)
    {
        double end = now + ms;
        while (now < end) {
            double step = std::min(1000.0 / 60, end - now);
            now += step;
            for (auto& player : players) {
                player.stateMs += step;
                if (progress && player.state == State::Playing)
                    player.quietMs = 0;
                else if (player.quietMs >= 0)
                    player.quietMs += step;
            }
            manager.tick();
        }
    }

    bool said(const std::string& start) const
    {
        for (auto& line : lines) {
            if (!line.compare(0, start.size(), start))
                return true;
        }
        return false;
    }

    bool up() const { return manager.state() == IdleState::Screensaver; }
};

IdlePlayer player(const char* name, State state, double quietMs = -1)
{
    IdlePlayer out;
    out.name = name;
    out.state = state;
    out.quietMs = quietMs;
    return out;
}

void settings()
{
    auto none = [](const char*) -> const char* { return nullptr; };
    auto def = IdleSettings::read(true, none, 1800);
    CHECK(def.on && def.screensaverSeconds == 1800 && def.moveSeconds == 30);
    CHECK(IdleSettings::read(true, none).screensaverSeconds == 900);
    auto set = [](const char* name) -> const char* {
        if (!strcmp(name, "IDLE_SCREENSAVER_SECONDS"))
            return "60";
        if (!strcmp(name, "IDLE_SCREENSAVER_MOVE_SECONDS"))
            return "10";
        return nullptr;
    };
    auto changed = IdleSettings::read(true, set, 1800);
    CHECK(changed.screensaverSeconds == 60 && changed.moveSeconds == 10);
    auto off = [](const char* name) -> const char* { return !strcmp(name, "IDLE") ? "0" : nullptr; };
    CHECK(!IdleSettings::read(true, off, 1800).on);
    CHECK(IdleSettings::read(true, none, 1800).line().find("IDLE_SCREENSAVER_SECONDS=1800") != std::string::npos);
    // Biscotti Web passes false: off until IDLE=1, and the 30 minutes stay once it's on.
    auto on = [](const char* name) -> const char* { return !strcmp(name, "IDLE") ? "1" : nullptr; };
    CHECK(!IdleSettings::read(false, none, 1800).on);
    CHECK(!IdleSettings::read(false, off, 1800).on);
    auto biscottiWebOn = IdleSettings::read(false, on, 1800);
    CHECK(biscottiWebOn.on && biscottiWebOn.screensaverSeconds == 1800);
    CHECK(IdleSettings::read(false, none, 1800).line().find("IDLE=0") != std::string::npos);
}

void comesAfterThirtyMinutes()
{
    Rig rig;
    rig.run(kThirtyMinutes - 5000);
    CHECK(!rig.up());
    rig.run(10000);
    CHECK(rig.up());
    CHECK(rig.said("idle: screensaver on at"));
    // It moves about every 30 seconds, to a new place.
    IdleRect first = rig.manager.scene().place[0];
    rig.run(32000);
    IdleRect second = rig.manager.scene().place[0];
    CHECK(rig.said("idle: moved to"));
    CHECK(first.x != second.x || first.y != second.y);
    // Any input ends it at once.
    rig.manager.activity(IdleInput::Touch);
    CHECK(!rig.up() && rig.said("idle: woke by"));
}

void videosHoldItOff()
{
    // Inline playing, then the full-screen player, each for more than the 30 minutes.
    Rig rig;
    rig.players = { player("player 1", State::Playing, 0) };
    rig.run(2 * kThirtyMinutes);
    CHECK(!rig.up() && rig.said("idle: held off by video player 1"));
    rig.players = { player("player 2", State::Playing, 0) };
    rig.run(2 * kThirtyMinutes);
    CHECK(!rig.up() && rig.said("idle: held off by video player 2"));
    // It stops, and the 30 minutes start from there.
    rig.players = { player("player 2", State::Paused) };
    rig.run(kThirtyMinutes - 5000);
    CHECK(!rig.up());
    rig.run(10000);
    CHECK(rig.up());
}

void stoppedVideosDontCount()
{
    {
        // Playing with the position stuck: counts as stopped once it has sat 30 s.
        Rig rig;
        rig.progress = false;
        rig.players = { player("player 1", State::Playing, 0) };
        rig.run(kThirtyMinutes + 60000);
        CHECK(rig.up());
        CHECK(rig.said("idle: video player 1"));
    }
    {
        // Ended and failed ones, and audio alone.
        for (auto state : { State::Ended, State::Failed }) {
            Rig rig;
            rig.players = { player("player 1", state) };
            rig.run(kThirtyMinutes + 5000);
            CHECK(rig.up());
        }
        Rig rig;
        IdlePlayer audio = player("player 1", State::Playing, 0);
        audio.audioOnly = true;
        rig.players = { audio };
        rig.run(kThirtyMinutes + 5000);
        CHECK(rig.up());
    }
    {
        // A video that starts playing under the screensaver ends it.
        Rig rig;
        rig.run(kThirtyMinutes + 5000);
        CHECK(rig.up());
        rig.players = { player("player 1", State::Playing, 0) };
        rig.run(3000);
        CHECK(!rig.up());
    }
}

void inputWakes()
{
    {
        // A touch and a Wii Remote scroll push the screensaver back; a page's own timers aren't anything it hears.
        Rig rig;
        rig.run(kThirtyMinutes - 60000);
        IdleManager::GamePad sample;
        sample.touched = true;
        rig.manager.gamePad(sample);
        sample.touched = false;
        rig.manager.gamePad(sample);
        rig.run(kThirtyMinutes - 60000);
        CHECK(!rig.up());
        rig.manager.activity(IdleInput::Wiimote);
        rig.run(kThirtyMinutes - 60000);
        CHECK(!rig.up());
        rig.run(120000);
        CHECK(rig.up());
    }
    {
        // The press that wakes it goes no further.
        Rig rig;
        rig.run(kThirtyMinutes + 5000);
        IdleManager::GamePad sample;
        sample.hold = 0x8000;
        CHECK(rig.manager.gamePad(sample));
        CHECK(!rig.up());
        sample.hold = 0;
        CHECK(rig.manager.gamePad(sample));
        CHECK(!rig.manager.gamePad(sample));
    }
    {
        // A page asking to keep the screen awake is how a page could hold it off; the browser never
        // gives pages the call, so the manager has no hold and the time is the user's alone.
        Rig rig;
        rig.run(kThirtyMinutes + 5000);
        CHECK(rig.up());
    }
}

void clockText()
{
    if (!loadStockMessages())
        return;
    // 2012-08-25 15:12 UTC.
    const long long utc = 1345907520;
    BiscottiWeb::StartClockFormat us = BiscottiWeb::StartClockFormat::fromPack(true);
    auto text = BiscottiWeb::idleClockText(utc, -240, us);
    CHECK(text.time == "11:12 a.m." && text.date == "Sat 08/25/2012");
    // The offset carries daylight saving: the same moment an hour apart reads an hour apart.
    CHECK(BiscottiWeb::idleClockText(utc, -300, us).time == "10:12 a.m.");
    // Noon and midnight read 12.
    CHECK(BiscottiWeb::idleClockText(1345896000, 0, us).time == "12:00 p.m.");
    CHECK(BiscottiWeb::idleClockText(1345852800, 0, us).time == "12:00 a.m.");
    if (loadStockMessages("EU_German")) {
        auto german = BiscottiWeb::idleClockText(utc, 120, BiscottiWeb::StartClockFormat::fromPack(false));
        CHECK(german.time == "17:12");
        CHECK(german.date == "Sa 25.08.2012");
    }
    if (loadStockMessages("US_Spanish")) {
        auto spanish = BiscottiWeb::idleClockText(utc, -240, BiscottiWeb::StartClockFormat::fromPack(false));
        CHECK(spanish.date == "S\xc3\xa1" "b. 25/08/2012");
    }
    if (loadStockMessages("JP_Japanese")) {
        auto japanese = BiscottiWeb::idleClockText(utc, 540, BiscottiWeb::StartClockFormat::fromPack(false));
        CHECK(japanese.date == "\xe6\x97\xa5 2012/08/26" && japanese.time == "00:12");
    }
}

} // namespace

int main()
{
    settings();
    comesAfterThirtyMinutes();
    videosHoldItOff();
    stoppedVideosDontCount();
    inputWakes();
    clockText();
    if (failures) {
        fprintf(stderr, "idle-clock-test: %d failed\n", failures);
        return 1;
    }
    printf("idle-clock-test: all passed\n");
    return 0;
}
