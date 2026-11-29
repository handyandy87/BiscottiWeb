// Mac checks of DoubleTap.h: which taps pair up, where the zoom goes, and the point it scales about.
#include "../src/DoubleTap.h"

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
    return std::fabs(a - b) < 0.001;
}

static void pairing()
{
    DoubleTap taps;
    // Down and up times; the gap that counts runs from one lift to the next touch down.
    CHECK(!taps.tap(100, 100, 1, 1000, 1060));
    CHECK(taps.tap(110, 95, 1, 1310, 1370));
    // A third tap starts over.
    CHECK(!taps.tap(110, 95, 1, 1500, 1560));
    // Too slow (251 ms), too far (31 px), or on another tab.
    CHECK(!taps.tap(110, 95, 1, 1811, 1871));
    CHECK(!taps.tap(141, 95, 1, 2000, 2060));
    CHECK(!taps.tap(141, 95, 2, 2100, 2160));
    CHECK(taps.tap(141, 125, 2, 2300, 2360));
    // A drag in between keeps them apart.
    CHECK(!taps.tap(10, 10, 1, 3000, 3060));
    taps.reset();
    CHECK(!taps.tap(10, 10, 1, 3100, 3160));
    // 250 ms and 30 px zoomed on the stock applet; 300 ms and 40 px didn't.
    CHECK(!taps.tap(10, 10, 1, 4000, 4060));
    CHECK(taps.tap(40, 10, 1, 4310, 4370));
    CHECK(!taps.tap(10, 10, 1, 5000, 5060));
    CHECK(!taps.tap(10, 10, 1, 5360, 5420));
}

static void zoom()
{
    double fit = 854 / 1280.0;
    double most = 2.82842712;
    // At the fit, a block 600 view pixels wide fills the 1280 less the margins.
    auto in = tapZoom(fit, fit, most, 600, 1280, 0, 0);
    CHECK(in.kind == TapZoom::Kind::In && near(in.to, fit * 1270 / 600));
    // The stock browser never zoomed past 1.42, whatever the most.
    in = tapZoom(fit, fit, most, 100, 1280, 0, 0);
    CHECK(in.kind == TapZoom::Kind::In && near(in.to, 1.42) && kTapZoomMost == 1.42);
    // A narrow block stops at the most.
    in = tapZoom(fit, fit, most, 100, 1280, 0, 0);
    CHECK(in.kind == TapZoom::Kind::In && near(in.to, kTapZoomMost));
    // Zoomed in already, the block's width is at that zoom, so the same block asks for the same zoom.
    in = tapZoom(1.0, fit, most, 600 * 1.0 / fit, 1280, 0, 0);
    CHECK(in.kind == TapZoom::Kind::In && near(in.to, fit * 1270 / 600));

    // The next double tap goes back to where the first started.
    auto out = tapZoom(fit * 1270 / 600, fit, most, 1264, 1280, fit * 1270 / 600, fit);
    CHECK(out.kind == TapZoom::Kind::Out && near(out.to, fit));
    // Zoomed in from 1x, it goes back to 1x and not the fit, even over a narrow block.
    out = tapZoom(most, fit, most, 100, 1280, most, 1.0);
    CHECK(out.kind == TapZoom::Kind::Out && near(out.to, 1.0));
    // Zoomed some other way after, a block that already fills the view goes back to the fit.
    out = tapZoom(1.5, fit, most, 1270, 1280, fit * 1270 / 600, fit);
    CHECK(out.kind == TapZoom::Kind::Out && near(out.to, fit));
    // At the fit with no block, or one already as wide as the view, nothing happens.
    CHECK(tapZoom(fit, fit, most, 0, 1280, 0, 0).kind == TapZoom::Kind::None);
    CHECK(tapZoom(fit, fit, most, 1264, 1280, 0, 0).kind == TapZoom::Kind::None);
    // At the most, a narrow block has nothing more to give, so it goes back to the fit.
    out = tapZoom(most, fit, most, 100, 1280, 0, 0);
    CHECK(out.kind == TapZoom::Kind::Out && near(out.to, fit));
    CHECK(tapZoom(most, most, most, 100, 1280, 0, 0).kind == TapZoom::Kind::None);
}

// Where x goes when the view scales by ratio about anchor.
static double scaled(double x, double anchor, double ratio)
{
    return anchor + ratio * (x - anchor);
}

static void anchor()
{
    // A block 400 wide at 300 that zooms 2x is 800 wide, and lands in the middle of the 1280.
    double p = tapZoomAnchor(1, 2, 300, 400, 350, 1280);
    CHECK(near(scaled(300, p, 2), 240) && near(scaled(700, p, 2), 1040));
    // One that comes out wider than the view keeps the tapped point under the finger.
    p = tapZoomAnchor(1, 2.5, 200, 600, 400, 1280);
    CHECK(near(scaled(400, p, 2.5), 400));
    // But leaves no gap at its left edge...
    p = tapZoomAnchor(1, 2.5, 200, 600, 210, 1280);
    CHECK(near(scaled(200, p, 2.5), kTapZoomMargin));
    // ...or its right one.
    p = tapZoomAnchor(1, 2.5, 200, 600, 790, 1280);
    CHECK(near(scaled(800, p, 2.5), 1280 - kTapZoomMargin));
    // Zooming out, the tapped point stays put.
    CHECK(near(tapZoomAnchor(2, 1, 0, 0, 640, 1280), 640));
}

static void ease()
{
    TapZoomEase ease { 1, 2, 1000, 0, 0, 0, 0 };
    CHECK(ease.running());
    // Halfway through 15 frames is 2 to the half.
    CHECK(near(ease.step(1000 + 125, 15), std::sqrt(2.0)));
    CHECK(ease.running());
    CHECK(near(ease.step(1000 + 250, 15), 2));
    CHECK(!ease.running());
}

int main()
{
    pairing();
    zoom();
    anchor();
    ease();
    if (failures) {
        std::printf("double-tap-test: %d failed\n", failures);
        return 1;
    }
    std::printf("double-tap-test: ok\n");
    return 0;
}
