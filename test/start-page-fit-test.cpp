// Mac checks of StartPageFit.h: the zoom each page gets and how wide the start page comes out in
// the view, and so on the GamePad (the whole view scaled to 854) and the TV (the view as it is).
#include "../src/ScrollMath.h"
#include "../src/StartPageFit.h"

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

static void switchValue()
{
    CHECK(startPageFits(nullptr));
    CHECK(startPageFits(""));
    CHECK(startPageFits("1"));
    CHECK(!startPageFits("0"));
    CHECK(startPageFits("00"));
}

static void zoomPerPage()
{
    double layout = pageLayoutZoom(1280, nullptr);
    CHECK(near(layout, 1280.0 / 980));
    CHECK(near(pageZoomFor(true, true, layout), 1));
    CHECK(near(pageZoomFor(false, true, layout), layout));
    CHECK(near(pageZoomFor(true, false, layout), layout));
    CHECK(near(pageZoomFor(false, false, layout), layout));
}

// The start page is 854 rem wide with the zoom of the view's 1280 px: with the layout zoom it is
// 1280 * 1.306 = 1672 px of a 1280 px view, the cut off the console showed, and at 1 it is 1280.
static void startPageWidth()
{
    double layout = pageLayoutZoom(1280, nullptr);
    double before = startPageWidthInView(1280, pageZoomFor(true, false, layout));
    double after = startPageWidthInView(1280, pageZoomFor(true, true, layout));
    CHECK(near(before, 1280.0 * 1280 / 980));
    CHECK(near(after, 1280.0));
    // On the GamePad the view is drawn 854 wide, and on the TV as it is.
    CHECK(near(after * 854 / 1280, 854));
    CHECK(near(after, 1280));
    CHECK(before * 854 / 1280 > 854 + 200);
}

int main()
{
    switchValue();
    zoomPerPage();
    startPageWidth();
    if (failures)
        return 1;
    std::printf("start page fit: ok\n");
    return 0;
}
