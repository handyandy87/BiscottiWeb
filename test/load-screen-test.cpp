// Mac checks of LoadScreenTimer.h: how long the loading screen stays, how it leaves, and when the
// waiting sound starts and stops.
#include "../src/LoadScreenTimer.h"

#include <cstdio>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

int main()
{
    using Phase = LoadScreenTimer::Phase;
    {
        // The wait for a page counts from the re-arm, not from when the screen came up.
        LoadScreenTimer timer(20, 1000);
        timer.rearm(50);
        CHECK(timer.phase(60) == Phase::Idle);
        timer.start(100);
        timer.rearm(900);
        CHECK(timer.phase(1500) == Phase::Showing);
        CHECK(timer.phase(1900) == Phase::Leaving);
        timer.rearm(2000);
        CHECK(timer.phase(2000) == Phase::Leaving);
    }
    {
        LoadScreenTimer timer(20);
        CHECK(!timer.visible(0));
        // A page that's ready before the screen came up doesn't bring it.
        timer.ready(10);
        CHECK(timer.phase(10) == Phase::Idle);
        timer.start(100);
        CHECK(timer.visible(5000));
        CHECK(timer.phase(5000) == Phase::Showing);
        // The spinner's loop of 60 frames turns once a second.
        CHECK(timer.spinFrame(100, 60) == 0);
        CHECK(std::abs(timer.spinFrame(600, 60) - 30) < 1e-9);
        CHECK(std::abs(timer.spinFrame(1100, 60)) < 1e-9);
        timer.ready(5000);
        CHECK(timer.phase(5000) == Phase::Leaving);
        CHECK(LoadScreenTimer::barShown(Phase::Showing));
        CHECK(!LoadScreenTimer::barShown(timer.phase(5000)));
        CHECK(!LoadScreenTimer::barShown(Phase::Idle) && !LoadScreenTimer::barShown(Phase::Done));
        CHECK(timer.shownFor(9999) == 4900);
        // Out's 20 frames take 333 ms, and the screen is gone after.
        CHECK(timer.visible(5300));
        CHECK(timer.outFrame(5100) > 5 && timer.outFrame(5100) < 7);
        CHECK(!timer.visible(5334));
        CHECK(timer.phase(6000) == Phase::Done);
        // It doesn't come back.
        timer.start(7000);
        CHECK(!timer.visible(7000));
    }
    // No page by the timeout, and it leaves anyway.
    {
        LoadScreenTimer timer(20, 20000);
        timer.start(0);
        CHECK(timer.visible(19999));
        CHECK(timer.phase(20000) == Phase::Leaving);
        CHECK(timer.phase(20400) == Phase::Done);
    }

    // The waiting sound starts after the wait, repeats with the sound's length, and ends with the load.
    {
        WaitingLoop loop(2000);
        CHECK(!loop.step(false, 0, 1000));
        CHECK(!loop.step(true, 100, 1000));
        CHECK(!loop.step(true, 2000, 1000));
        CHECK(loop.step(true, 2100, 1000));
        CHECK(loop.playing());
        CHECK(!loop.step(true, 3000, 1000));
        CHECK(loop.step(true, 3100, 1000));
        CHECK(!loop.step(true, 3500, 1000));
        CHECK(!loop.step(false, 3600, 1000));
        CHECK(!loop.playing());
        // The next load waits again from its own start.
        CHECK(!loop.step(true, 4000, 1000));
        CHECK(!loop.step(true, 5900, 1000));
        CHECK(loop.step(true, 6000, 1000));
        // A sound with no length plays nothing.
        WaitingLoop none(0);
        CHECK(!none.step(true, 100, 0));
    }

    if (failures) {
        std::printf("load-screen-test: %d failed\n", failures);
        return 1;
    }
    std::printf("load-screen-test: ok\n");
    return 0;
}
