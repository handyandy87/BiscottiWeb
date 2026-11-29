// Mac checks of PageShadowModel.h: where the page's drop shadow goes on both screens and when none
// of it shows.
#include "../src/PageShadowModel.h"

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

int main()
{
    ShadowPlace place;
    // The GamePad's page box between the bars with a 1280x720 page: the page fits 665 wide and 374
    // tall in the middle, so the halo shows down both sides.
    Box pad { 0, 52, 854, 374 };
    CHECK(placeShadow(pad, 1280, 720, 854, 480, 25, place));
    CHECK(near(place.width, 665 + 50) && near(place.height, 374 + 50));
    CHECK(near(place.x, 426.5) && near(place.y, 52 + 187));
    // The window's top left corner, where the layout gets emitted, is the frame out from the page's.
    CHECK(near(place.left, 94 - 25) && near(place.top, 52 - 25));
    CHECK(near(place.left + place.width / 2, place.x) && near(place.top + place.height / 2, place.y));
    // A page that fills the TV leaves no halo on screen.
    CHECK(!placeShadow({ 0, 0, 1280, 720 }, 1280, 720, 1280, 720, 50, place));
    // A taller page on the TV leaves bars at the sides, and the halo shows there.
    CHECK(placeShadow({ 0, 0, 1280, 720 }, 960, 720, 1280, 720, 50, place));
    CHECK(near(place.width, 960 + 100) && near(place.height, 720 + 100) && near(place.x, 640) && near(place.y, 360));
    CHECK(near(place.left, 160 - 50) && near(place.top, -50));
    // A page filling the whole GamePad with the bars over it has none either.
    CHECK(!placeShadow({ 0, 0, 854, 480 }, 854, 480, 854, 480, 25, place));
    // But the box under the bars, short of the screen's edges, has.
    CHECK(placeShadow({ 0, 52, 854, 374 }, 854, 374, 854, 480, 25, place));
    // Nothing to place around.
    CHECK(!placeShadow({ 0, 0, 0, 0 }, 1280, 720, 854, 480, 25, place));
    CHECK(!placeShadow(pad, 0, 720, 854, 480, 25, place));
    CHECK(!placeShadow(pad, 1280, 720, 854, 480, 0, place));
    // The frame follows the screen's width from the layout's canvas.
    CHECK(near(shadowFrame(25, 854, 854), 25));
    CHECK(near(shadowFrame(50, 1280, 1920), 75));
    CHECK(near(shadowFrame(50, 0, 1920), 50));
    if (failures)
        return 1;
    std::puts("page-shadow-test: ok");
    return 0;
}
