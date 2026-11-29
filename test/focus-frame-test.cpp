// Mac checks of FocusFrameModel.h: where the D-pad's frame goes on both screens through scroll and
// zoom, and when it plays In and Out.
#include "../src/FocusFrameModel.h"

#include <cmath>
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

static bool near(double a, double b)
{
    return std::fabs(a - b) < 0.01;
}

static void geometry()
{
    // The GamePad's page box between the bars, 854 wide, and the TV's whole screen.
    Box pad { 0, 52, 854, 480 - 52 - 54 };
    Box tv { 0, 0, 1280, 720 };
    FramePlace place;
    CHECK(placeFrame({ 100, 200, 300, 40 }, 1280, 720, tv, place));
    CHECK(near(place.x, 250) && near(place.y, 220) && near(place.width, 300) && near(place.height, 40));
    CHECK(placeFrame({ 100, 200, 300, 40 }, 1280, 720, pad, place));
    CHECK(near(place.x, 250 * 854 / 1280.0) && near(place.width, 300 * 854 / 1280.0));
    CHECK(near(place.y, 52 + 220 * 374 / 720.0) && near(place.height, 40 * 374 / 720.0));

    // A page box that doesn't start at the corner moves the frame with it.
    CHECK(placeFrame({ 100, 200, 300, 40 }, 1280, 720, { 100, 50, 640, 360 }, place));
    CHECK(near(place.x, 100 + 125) && near(place.y, 50 + 110) && near(place.width, 150));

    // The engine's rect already has the scroll and the zoom in it: a page scrolled 150 down and
    // zoomed 2x moves the link up and doubles it, and the frame goes with it.
    CHECK(placeFrame({ 200, 250, 600, 80 }, 1280, 720, tv, place));
    CHECK(near(place.x, 500) && near(place.y, 290) && near(place.width, 600) && near(place.height, 80));

    // Half off the top, only the half showing gets the frame; all the way off, none.
    CHECK(placeFrame({ 100, -20, 300, 40 }, 1280, 720, tv, place));
    CHECK(near(place.y, 10) && near(place.height, 20));
    CHECK(!placeFrame({ 100, -60, 300, 40 }, 1280, 720, tv, place));
    CHECK(!placeFrame({ 1280, 100, 30, 30 }, 1280, 720, tv, place));
    CHECK(!placeFrame({ 0, 0, 30, 30 }, 0, 720, tv, place));

    // The layout's window is 60x80 around its 30x40 node at the end of In: 30 and 40 more than the
    // element on the TV, two thirds of that on the GamePad.
    CHECK(near(frameSize(300, 60, kFrameNodeWidth, 1), 330));
    CHECK(near(frameSize(40, 80, kFrameNodeHeight, 1), 80));
    CHECK(near(frameSize(200, 60, kFrameNodeWidth, 854 / 1280.0), 220.0125));
}

static void timing()
{
    FocusFrameTimer timer(8, 10);
    ViewRect link { 10, 20, 100, 20 };
    ViewRect other { 10, 60, 100, 20 };
    // Focus a tap or a script gave shows no frame.
    CHECK(!timer.update(true, link, false, false, 1000));
    CHECK(!timer.pose(1000).drawn);

    // A D-pad press plays In onto the link, 8 frames.
    CHECK(timer.update(true, link, true, false, 1000));
    auto pose = timer.pose(1000 + 50);
    CHECK(pose.drawn && !pose.out && near(pose.frame, 3) && pose.rect == link);
    CHECK(near(timer.pose(1000 + 1000).frame, 8));

    // Scrolling moves the element with no press: the frame follows and In doesn't play again.
    ViewRect scrolled { 10, 0, 100, 20 };
    CHECK(!timer.update(true, scrolled, false, false, 2000));
    pose = timer.pose(2000);
    CHECK(pose.rect == scrolled && near(pose.frame, 8));

    // A press that lands on another link plays In there.
    timer.update(true, other, true, false, 3000);
    pose = timer.pose(3000);
    CHECK(pose.rect == other && near(pose.frame, 0));
    // A press that leaves focus where it was doesn't.
    CHECK(!timer.update(true, other, true, false, 3500));
    CHECK(near(timer.pose(3500).frame, 8));

    // Losing focus plays Out where it was, 10 frames, then nothing.
    timer.update(false, { }, false, false, 4000);
    pose = timer.pose(4000 + 100);
    CHECK(pose.drawn && pose.out && near(pose.frame, 6) && pose.rect == other);
    CHECK(!timer.pose(4000 + 200).drawn);

    // A touch on the page takes it away too, and the next press brings it back.
    timer.update(true, link, true, false, 5000);
    CHECK(timer.shown());
    timer.update(true, link, false, true, 5100);
    CHECK(!timer.shown() && timer.pose(5100).out);
    timer.update(true, link, false, false, 6000);
    CHECK(!timer.pose(6000).drawn);
}

int main()
{
    geometry();
    timing();
    if (failures) {
        std::printf("focus-frame-test: %d failed\n", failures);
        return 1;
    }
    std::printf("focus-frame-test: ok\n");
    return 0;
}
