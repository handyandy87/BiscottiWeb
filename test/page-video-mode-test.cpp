// Mac checks of PageVideoMode.h: what a page's wiiu.videoplayer reads and asks for while the
// full-screen player is up and while it isn't.
#include "../src/PageVideoMode.h"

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
    PageVideoMode mode;

    // No player: reads 0, ends nothing, and asks for nothing.
    CHECK(mode.viewMode() == 0);
    CHECK(!mode.end());
    mode.setViewMode(1);
    auto none = mode.take();
    CHECK(none.viewMode == -1 && !none.end);

    // A player on both screens reads 0, on the TV alone 1.
    mode.update(true, false);
    CHECK(mode.viewMode() == 0);
    mode.update(true, true);
    CHECK(mode.viewMode() == 1);

    // A mode the page sets reads back before the loop acts, and the loop takes it once.
    mode.setViewMode(0);
    CHECK(mode.viewMode() == 0);
    auto asked = mode.take();
    CHECK(asked.viewMode == 0 && !asked.end);
    CHECK(mode.take().viewMode == -1);
    // The loop then moves the player, and the page reads the new state.
    mode.update(true, false);
    CHECK(mode.viewMode() == 0);

    // Anything but 0 and 1 is turned away.
    mode.setViewMode(2);
    mode.setViewMode(-1);
    CHECK(mode.take().viewMode == -1);

    // end() says there was a player, and the loop sees it once.
    CHECK(mode.end());
    auto ended = mode.take();
    CHECK(ended.end && ended.viewMode == -1);
    CHECK(!mode.take().end);

    // The player closing drops what was asked and reads 0 again.
    mode.update(true, true);
    mode.setViewMode(0);
    CHECK(mode.end());
    mode.update(false, false);
    CHECK(mode.viewMode() == 0);
    auto dropped = mode.take();
    CHECK(dropped.viewMode == -1 && !dropped.end);
    CHECK(!mode.end());

    // Closed with tvOnly still set by the caller reads 0.
    mode.update(false, true);
    CHECK(mode.viewMode() == 0);

    // Closed with a video playing: a set or end() asks to open the player, answers true, and the
    // mode reads back as set. Two videos is the loop's pick; this only knows there is one to open.
    PageVideoMode live;
    live.setCandidate(true);
    live.setViewMode(1);
    CHECK(live.viewMode() == 1);
    auto calls = live.takeCalls();
    CHECK(calls.size() == 1 && calls[0].accepted && calls[0].mode == 1);
    CHECK(live.takeOpen());
    CHECK(!live.takeOpen());
    live.update(true, true);
    auto applied = live.take();
    CHECK(applied.viewMode == 1 && !applied.end);
    live.update(false, false);
    CHECK(live.viewMode() == 0);

    live.setCandidate(true);
    CHECK(live.end());
    CHECK(live.takeOpen());
    live.update(true, false);
    CHECK(live.take().end);
    live.update(false, false);

    // Closed with nothing playing: refused, nothing opens, viewMode stays 0, end() is false.
    PageVideoMode idle;
    idle.setCandidate(false);
    idle.setViewMode(1);
    CHECK(idle.viewMode() == 0);
    CHECK(!idle.end());
    CHECK(!idle.takeOpen());
    auto refused = idle.takeCalls();
    CHECK(refused.size() == 2 && !refused[0].accepted && !refused[1].accepted);
    CHECK(idle.takeCalls().empty());
    // A bad mode is refused even with a video playing.
    idle.setCandidate(true);
    idle.setViewMode(2);
    CHECK(!idle.takeOpen() && !idle.takeCalls()[0].accepted);
    // With the player open the pass's candidate doesn't matter.
    idle.update(true, false);
    idle.setCandidate(false);
    CHECK(idle.end());
    CHECK(!idle.takeOpen());

    // A call that no player was opened for doesn't wait for the next one.
    PageVideoMode stale;
    stale.setCandidate(true);
    CHECK(stale.end());
    stale.setViewMode(1);
    CHECK(stale.takeOpen());
    stale.dropUnserved();
    stale.update(true, false);
    auto left = stale.take();
    CHECK(!left.end && left.viewMode < 0);

    if (failures) {
        std::printf("page-video-mode-test: %d failed\n", failures);
        return 1;
    }
    std::printf("page-video-mode-test: all passed\n");
    return 0;
}
