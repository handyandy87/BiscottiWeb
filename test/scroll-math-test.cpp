// Mac checks for ScrollMath.h: which way a drag and the stick move the page, the page's box between
// the GamePad's bars, the scroll indicators' places and their fade.

#include "../src/ScrollMath.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>

using namespace BiscottiWeb;

static int failures = 0;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

static bool near(double a, double b)
{
    return std::fabs(a - b) < 0.01;
}

// The GamePad's bars, as Shell.h has them.
constexpr int kTopBar = 32;
constexpr int kToolbar = 50;

static void directions()
{
    // A finger going down 10 px: as it is, the view goes up the page, so the content follows the
    // finger down. Inverted, the view goes down and the content up, against the finger.
    auto follow = dragScroll(0, 10, false);
    CHECK(near(follow.x, 0) && near(follow.y, -10));
    auto against = dragScroll(0, 10, true);
    CHECK(near(against.y, 10));
    auto right = dragScroll(10, 0, false);
    CHECK(near(right.x, -10));
    CHECK(near(dragScroll(10, 0, true).x, 10));

    // The stick pushed up, VPAD's y positive: the view goes up the page and the content comes down,
    // as in every browser. That is the way a finger going down moves it as it is.
    auto up = stickScroll(0, 1);
    CHECK(near(up.y, -1));
    CHECK(near(dragScroll(0, 1, false).y, up.y));
    // Pushed down, the view goes down the page, as a finger going up moves it.
    auto down = stickScroll(0, -1);
    CHECK(near(down.y, 1));
    CHECK(near(dragScroll(0, -1, false).y, down.y));
    // Pushed right, the view goes right and the content left, as a finger going left moves it.
    auto stickRight = stickScroll(1, 0);
    CHECK(near(stickRight.x, 1));
    CHECK(near(dragScroll(-1, 0, false).x, stickRight.x));
    auto stickLeft = stickScroll(-1, 0);
    CHECK(near(stickLeft.x, -1));
    CHECK(near(dragScroll(1, 0, false).x, stickLeft.x));
    // So inverted, a drag goes the other way from the stick on both axes.
    CHECK(near(dragScroll(0, 1, true).y, -up.y));
    CHECK(near(dragScroll(-1, 0, true).x, -stickRight.x));
    // A push on a diagonal moves both axes, and one sample on a single axis leaves the other alone.
    auto diagonal = stickScroll(0.5, 0.5);
    CHECK(near(diagonal.x, 0.5) && near(diagonal.y, -0.5));
    CHECK(near(stickScroll(1, 0).y, 0) && near(stickScroll(0, 1).x, 0));
}

// The engine side of a scroll: View::scroll hands the wheel the negated move, and the fallback for a
// wheel nobody handled passes the wheel's delta to scrollBy, which takes the position off by it.
// This is the same arithmetic as View::scroll and WebPage::handleWheelEvent, to show the sign that
// reaches the view.
static int engineViewMove(int move)
{
    int wheel = -move;
    int fallbackDelta = wheel;
    return -fallbackDelta;
}

static void stickAndDragAgainstEngine()
{
    // Every move reaches the view with its own sign, so the stick pushed up goes up the page, and
    // a finger going down does too.
    CHECK(engineViewMove(5) == 5);
    CHECK(engineViewMove(-5) == -5);
    CHECK(engineViewMove(static_cast<int>(stickScroll(0, 1).y * 16)) < 0);
    CHECK(engineViewMove(static_cast<int>(stickScroll(0, -1).y * 16)) > 0);
    CHECK(engineViewMove(static_cast<int>(stickScroll(1, 0).x * 16)) > 0);
    CHECK(engineViewMove(static_cast<int>(stickScroll(-1, 0).x * 16)) < 0);
    CHECK(engineViewMove(static_cast<int>(dragScroll(0, 10, false).y)) < 0);
    CHECK(engineViewMove(static_cast<int>(dragScroll(0, -10, false).y)) > 0);
    CHECK(engineViewMove(static_cast<int>(dragScroll(10, 0, false).x)) < 0);
    CHECK(engineViewMove(static_cast<int>(dragScroll(-10, 0, false).x)) > 0);

    // The log names the heading the same way.
    CHECK(!strcmp(viewHeading(stickScroll(0, 1).x, stickScroll(0, 1).y), "up"));
    CHECK(!strcmp(viewHeading(stickScroll(0, -1).x, stickScroll(0, -1).y), "down"));
    CHECK(!strcmp(viewHeading(stickScroll(1, 0).x, stickScroll(1, 0).y), "right"));
    CHECK(!strcmp(viewHeading(stickScroll(-1, 0).x, stickScroll(-1, 0).y), "left"));
    CHECK(!strcmp(viewHeading(1, 1), "down and right"));
    CHECK(!strcmp(viewHeading(0, 0), "nowhere"));
}

// The page-end guard looks at the same sign the stick and the drag send: a push toward the top at
// the top has no room, in the middle and at the bottom it has, and the other way round.
static void pageEnds()
{
    ScrollAxis top { 0, 720, 3000 };
    ScrollAxis middle { 1000, 720, 3000 };
    ScrollAxis bottom { 2280, 720, 3000 };
    ScrollAxis wide { 100, 1280, 1280 };
    for (bool byStick : { true, false }) {
        // Toward the top: the stick pushed up, or a finger going down.
        auto towardTop = byStick ? stickScroll(0, 1) : dragScroll(0, 10, false);
        CHECK(!scrollHasRoom(top, towardTop.y));
        CHECK(scrollHasRoom(middle, towardTop.y));
        CHECK(scrollHasRoom(bottom, towardTop.y));
        // Toward the bottom: the stick pushed down, or a finger going up.
        auto towardBottom = byStick ? stickScroll(0, -1) : dragScroll(0, -10, false);
        CHECK(scrollHasRoom(top, towardBottom.y));
        CHECK(scrollHasRoom(middle, towardBottom.y));
        CHECK(!scrollHasRoom(bottom, towardBottom.y));
        // A page as wide as the view has no room sideways either way.
        auto toRight = byStick ? stickScroll(1, 0) : dragScroll(-10, 0, false);
        auto toLeft = byStick ? stickScroll(-1, 0) : dragScroll(10, 0, false);
        CHECK(!scrollHasRoom(wide, toRight.x) && !scrollHasRoom(wide, toLeft.x));
    }
}

static void pageBox()
{
    // The bars over the page by default, like the console browser's 854x480 canvas: the page's
    // first rows sit under the top bar and it takes the whole width.
    CHECK(!pageBetweenBars(nullptr));
    CHECK(!pageBetweenBars("0"));
    CHECK(!pageBetweenBars(""));
    CHECK(!pageBetweenBars("10"));
    CHECK(pageBetweenBars("1"));
    auto whole = fitPage(gamePadPageBox(854, 480, kTopBar, kToolbar, false, pageBetweenBars(nullptr)), 1280, 720);
    CHECK((whole == Box { 0, 0, 854, 480 }));
    CHECK(whole.y < kTopBar);

    // Between the bars, a 720p page: as tall as the space, centered across.
    auto box = gamePadPageBox(854, 480, kTopBar, kToolbar, false, true);
    CHECK((box == Box { 0, 32, 854, 398 }));
    auto page = fitPage(box, 1280, 720);
    CHECK((page == Box { 73, 32, 708, 398 }));
    // Its first row starts under the top bar, and its last one ends over the toolbar.
    CHECK(page.y >= kTopBar);
    CHECK(page.y + page.height <= 480 - kToolbar);
    // A touch on the screen row right under the top bar lands on the page's first rows.
    int row = (kTopBar - page.y) * 720 / page.height;
    CHECK(row == 0);
    int nextRow = (kTopBar + 1 - page.y) * 720 / page.height;
    CHECK(nextRow <= 2);

    // The toolbar slid away gives the page the bottom too.
    auto open = fitPage(gamePadPageBox(854, 480, kTopBar, kToolbar, true, true), 1280, 720);
    CHECK((open == Box { 29, 32, 796, 448 }));
    CHECK(open.y >= kTopBar && open.y + open.height <= 480);

    // A 480p set's page, 854x480.
    auto small = fitPage(box, 854, 480);
    CHECK(small.y == kTopBar && small.height == 398 && small.y + small.height <= 480 - kToolbar);
    CHECK(small.width == 708);

    // A box the page's shape within a pixel is taken whole.
    CHECK((fitPage({ 0, 0, 1281, 720 }, 1280, 720) == Box { 0, 0, 1281, 720 }));
    CHECK((fitPage({ 0, 0, 0, 720 }, 1280, 720) == Box {}));
}

static void indicators()
{
    Box page { 73, 32, 708, 398 };
    // A page five times the view's height, at the top.
    ScrollAxis axis { 0, 720, 3600 };
    auto top = placeIndicator(page, axis, true, false, 24, 64);
    CHECK(top.shown && top.atStart && !top.atEnd);
    CHECK(near(top.width, 24));
    CHECK(near(top.height, 398.0f / 5));
    CHECK(near(top.centerX, 73 + 708 - 12));
    CHECK(near(top.centerY - top.height / 2, 32));
    // At the bottom, its end is the page's.
    axis.position = 2880;
    auto bottom = placeIndicator(page, axis, true, false, 24, 64);
    CHECK(bottom.atEnd && !bottom.atStart);
    CHECK(near(bottom.centerY + bottom.height / 2, 32 + 398));
    // Halfway, its middle is the track's.
    axis.position = 1440;
    CHECK(near(placeIndicator(page, axis, true, false, 24, 64).centerY, 32 + 398 / 2.0));
    // Past the end, as a rubber band can leave it, it stays at the end.
    axis.position = 4000;
    CHECK(placeIndicator(page, axis, true, false, 24, 64).atEnd);
    // A long page gets the shortest the layout is long.
    ScrollAxis tall { 0, 720, 720 * 100 };
    CHECK(near(placeIndicator(page, tall, true, false, 24, 64).height, 64));
    // A page that fits gets none.
    CHECK(!placeIndicator(page, { 0, 720, 720 }, true, false, 24, 64).shown);
    CHECK(!placeIndicator(page, { 0, 0, 0 }, true, false, 24, 64).shown);

    // The horizontal one along the bottom, stopping short of the vertical one's corner.
    ScrollAxis wide { 0, 1280, 2560 };
    auto across = placeIndicator(page, wide, false, true, 24, 64);
    CHECK(across.shown);
    CHECK(near(across.height, 24));
    CHECK(near(across.centerY, 32 + 398 - 12));
    CHECK(near(across.width, (708 - 24) / 2.0));
    CHECK(near(across.centerX - across.width / 2, 73));
    wide.position = 1280;
    across = placeIndicator(page, wide, false, true, 24, 64);
    CHECK(near(across.centerX + across.width / 2, 73 + 708 - 24));

    // The TV's, at its size, over the whole 1280x720 TV.
    auto tv = placeIndicator({ 0, 0, 1280, 720 }, { 0, 720, 1440 }, true, false, 36, 96);
    CHECK(near(tv.centerX, 1280 - 18) && near(tv.height, 360));

    // A touch near the right or bottom edge of the page, and not one in the middle or off it.
    CHECK(nearIndicatorEdge(page, 73 + 700, 200, 24));
    CHECK(nearIndicatorEdge(page, 300, 32 + 390, 24));
    CHECK(!nearIndicatorEdge(page, 300, 200, 24));
    CHECK(!nearIndicatorEdge(page, 800, 200, 24));
}

static void fade()
{
    // 10 frames in and out at 60 a second, held a second.
    IndicatorFade fade(10, 10, 1000);
    CHECK(!fade.visible());
    fade.wake(0);
    CHECK(fade.phase() == IndicatorFade::Phase::In);
    CHECK(near(fade.frame(100), 6));
    fade.step(100);
    CHECK(fade.phase() == IndicatorFade::Phase::In);
    fade.step(170);
    CHECK(fade.phase() == IndicatorFade::Phase::Shown);
    CHECK(!fade.moving());
    // Scrolling on keeps it up.
    fade.wake(600);
    fade.step(1500);
    CHECK(fade.phase() == IndicatorFade::Phase::Shown);
    // A second after the last scroll it goes out, from then.
    fade.step(1650);
    CHECK(fade.phase() == IndicatorFade::Phase::Out);
    CHECK(near(fade.frame(1650), 3));
    // Coming back halfway out starts In halfway.
    fade.wake(1683.3);
    CHECK(fade.phase() == IndicatorFade::Phase::In);
    CHECK(std::fabs(fade.frame(1683.3) - 5) < 0.1);
    fade.step(1770);
    CHECK(fade.phase() == IndicatorFade::Phase::Shown);
    // Left alone it goes out and away.
    fade.step(2700);
    CHECK(fade.phase() == IndicatorFade::Phase::Out);
    fade.step(2900);
    CHECK(fade.phase() == IndicatorFade::Phase::Hidden);
    CHECK(!fade.visible());
    // A loop that came late steps straight through to hidden.
    fade.wake(5000);
    fade.step(9000);
    CHECK(!fade.visible());
}

static void touchPoint()
{
    double x = 0;
    double y = 0;
    // The GamePad's page between the bars, the TV's whole screen.
    CHECK(touchOnTv(427, 40, { 0, 40, 854, 400 }, { 0, 0, 1280, 720 }, x, y));
    CHECK(std::fabs(x - 640) < 1 && std::fabs(y) < 0.001);
    CHECK(touchOnTv(854, 440, { 0, 40, 854, 400 }, { 0, 0, 1280, 720 }, x, y));
    CHECK(std::fabs(x - 1280) < 0.001 && std::fabs(y - 720) < 0.001);
    // On a bar, off the page.
    CHECK(!touchOnTv(100, 20, { 0, 40, 854, 400 }, { 0, 0, 1280, 720 }, x, y));
    CHECK(!touchOnTv(100, 100, { 0, 0, 0, 0 }, { 0, 0, 1280, 720 }, x, y));
}

static void barDrag()
{
    // The main settings page: 1095 pixels to scroll and 309 for the thumb to travel.
    CHECK(near(barDragScroll(0, 309, 309, 1095), 1095));
    CHECK(near(barDragScroll(0, 30.9, 309, 1095), 109.5));
    // Up from the middle, and past either end it stops there.
    CHECK(near(barDragScroll(500, -100, 309, 1095), 500 - 100 * 1095 / 309.0));
    CHECK(near(barDragScroll(500, -1000, 309, 1095), 0));
    CHECK(near(barDragScroll(500, 1000, 309, 1095), 1095));
    // A bar with nowhere to go, or a page with nothing to scroll, stays put.
    CHECK(near(barDragScroll(0, 10, 0, 1095), 0));
    CHECK(near(barDragScroll(200, 10, 309, 0), 0));
}

// The Cemu test page: a heading, a text link, then two 200x150 images whose tops are 96 page pixels
// down. The console browser shows them 174 px wide with the heading's first row at y 48.
static void pageScale()
{
    // 980 wide by default on a 720p set's 1280 view, so the GamePad's fit is 854 / 980.
    double zoom = pageLayoutZoom(1280, nullptr);
    CHECK(std::fabs(zoom - 1280.0 / 980) < 1e-9);
    auto whole = fitPage(gamePadPageBox(854, 480, kTopBar, kToolbar, false, false), 1280, 720);
    double scale = static_cast<double>(whole.width) / 1280 * zoom;
    CHECK(std::fabs(scale - 0.8714) < 0.0005);
    CHECK(std::lround(200 * scale) == 174);
    // The old 1280 layout, and other widths.
    CHECK(pageLayoutZoom(1280, "0") == 1);
    CHECK(pageLayoutZoom(1280, "1280") == 1);
    CHECK(std::fabs(pageLayoutZoom(1280, "1024") - 1.25) < 1e-9);
    CHECK(std::fabs(pageLayoutZoom(1280, "") - 1280.0 / 980) < 1e-9);
    CHECK(std::fabs(pageLayoutZoom(1280, "100") - 1280.0 / 980) < 1e-9);
    CHECK(pageLayoutZoom(1280, "wide") == 1);
    // A 480p set's 854 view gets the same layout and the same GamePad scale.
    double small = pageLayoutZoom(854, nullptr);
    auto smallBox = fitPage(gamePadPageBox(854, 480, kTopBar, kToolbar, false, false), 854, 480);
    CHECK(std::fabs(static_cast<double>(smallBox.width) / 854 * small - scale) < 1e-9);
    // On the TV's 1280, a page pixel is 1280 / 980 of a TV pixel.
    CHECK(std::lround(200 * zoom) == 261);
}

static void topDrop()
{
    CHECK(pageBelowTopBar(nullptr));
    CHECK(pageBelowTopBar("1"));
    CHECK(!pageBelowTopBar("0"));

    // A new page starts at the top bar's bottom and runs that far off the screen's.
    auto box = gamePadPageBox(854, 480, kTopBar, kToolbar, false, false, kTopBar);
    CHECK((box == Box { 0, 32, 854, 480 }));
    auto page = fitPage(box, 1280, 720);
    CHECK((page == Box { 0, 32, 854, 480 }));
    // The test page's heading starts at y 48, under the top bar's 32, and the images 116, against 113 on the console browser, whose fonts are a little shorter.
    double scale = 854.0 / 980;
    CHECK(std::lround(page.y + 18 * scale) == 48);
    CHECK(std::lround(page.y + 96 * scale) == 116);
    CHECK(page.y + 18 * scale >= kTopBar);

    // A scroll down takes up the drop before the page moves, and only what's left scrolls it.
    auto down = takeTopDrop(kTopBar, kTopBar, 10, true);
    CHECK(down.drop == 22 && down.rest == 0);
    down = takeTopDrop(down.drop, kTopBar, 30, true);
    CHECK(down.drop == 0 && down.rest == 8);
    CHECK((gamePadPageBox(854, 480, kTopBar, kToolbar, false, false, 0) == Box { 0, 0, 854, 480 }));
    // Up gives the drop back only once the page is at its top.
    auto up = takeTopDrop(0, kTopBar, -12, false);
    CHECK(up.drop == 0 && up.rest == -12);
    up = takeTopDrop(0, kTopBar, -12, true);
    CHECK(up.drop == 12 && up.rest == 0);
    up = takeTopDrop(up.drop, kTopBar, -40, true);
    CHECK(up.drop == kTopBar && up.rest == -20);
    // Sideways leaves it.
    auto still = takeTopDrop(5, kTopBar, 0, true);
    CHECK(still.drop == 5 && still.rest == 0);
    // Between the bars the box doesn't move.
    CHECK((gamePadPageBox(854, 480, kTopBar, kToolbar, false, true) == Box { 0, 32, 854, 398 }));
}

static void bottomLift()
{
    const int toolbarTop = 480 - kToolbar;
    // scroll.html at the end of its scroll, 994 rows of page in a 720 row view on the whole GamePad:
    // unlifted, 75 rows of it, the red box, stay under the toolbar. The lift brings all of it up and
    // the area's top reaches 75 rows further than the engine's own end.
    auto scroll = gamePadPageExtent({ 0, 0, 854, 480 }, toolbarTop, 720, 994);
    CHECK(scroll.areaWidth == 854 && scroll.areaHeight == 430);
    CHECK(scroll.lift == kToolbar);
    CHECK(scroll.hiddenUnlifted == 75 && scroll.hidden == 0);
    CHECK(scroll.maxScroll == 274 + 75);
    // media/index.html's long list, at the fit and zoomed in twice: the lift is the toolbar's either
    // way, and the end it reaches grows with the page.
    auto index = gamePadPageExtent({ 0, 0, 854, 480 }, toolbarTop, 720, 3200);
    CHECK(index.lift == kToolbar && index.hidden == 0 && index.maxScroll == 3200 - 720 + 75);
    auto zoomed = gamePadPageExtent({ 0, 0, 854, 480 }, toolbarTop, 720, 6400);
    CHECK(zoomed.lift == kToolbar && zoomed.hidden == 0 && zoomed.maxScroll == 6400 - 720 + 75);
    // Drawn smaller, the page's bottom is only 2 rows under the toolbar's top.
    auto small = gamePadPageExtent(fitPage({ 85, 48, 683, 384 }, 1280, 720), toolbarTop, 720, 994);
    CHECK(small.lift == 2 && small.hidden == 0);
    // A page shorter than its view lifts only as far as its content's bottom.
    auto shortPage = gamePadPageExtent({ 0, 0, 854, 480 }, toolbarTop, 720, 700);
    CHECK(shortPage.hiddenUnlifted == 55 && shortPage.hidden == 0);
    CHECK(near(shortPage.lift, 50 - 20.0 * 480 / 720));
    CHECK(gamePadPageExtent({ 0, 0, 854, 480 }, toolbarTop, 720, 600).lift == 0);
    // With the toolbar away the page's bottom is the screen's.
    auto away = gamePadPageExtent({ 0, 0, 854, 480 }, 480, 720, 994);
    CHECK(away.lift == 0 && away.hidden == 0 && away.areaHeight == 480 && away.maxScroll == 274);

    // Down at the end lifts the page before anything else, and up lowers it before the page moves.
    auto down = takeBottomLift(0, kToolbar, 10, true);
    CHECK(down.lift == 10 && down.rest == 0);
    down = takeBottomLift(down.lift, kToolbar, 60, true);
    CHECK(down.lift == kToolbar && down.rest == 20);
    auto notEnd = takeBottomLift(0, kToolbar, 10, false);
    CHECK(notEnd.lift == 0 && notEnd.rest == 10);
    auto up = takeBottomLift(kToolbar, kToolbar, -20, true);
    CHECK(up.lift == 30 && up.rest == 0);
    up = takeBottomLift(up.lift, kToolbar, -40, false);
    CHECK(up.lift == 0 && up.rest == -10);
    // The toolbar sliding away takes the room and the lift with it.
    auto gone = takeBottomLift(30, 0, 0, true);
    CHECK(gone.lift == 0 && gone.rest == 0);
}

static void keyboardLifting()
{
    auto lift = [](int top, int bottom) { return keyboardLift(top, bottom, kKeyboardTop, kKeyboardMargin, kTopBar, 480); };
    // With the keys alone up for a field, the edge is the strip over them, 40 rows above the keys.
    auto stripLift = [](int top, int bottom) { return keyboardLift(top, bottom, keyboardEdge(true), kKeyboardMargin, kTopBar, 480, kKeyboardTop); };
    CHECK(keyboardEdge(true) == kKeyboardStripTop);
    CHECK(keyboardEdge(false) == kKeyboardTop);
    // The int32 run: the field at rows 187 to 231 ends with its bottom the margin above the strip, 178.
    CHECK(stripLift(187, 231) == 231 + kKeyboardMargin - kKeyboardStripTop);
    CHECK(231 - stripLift(187, 231) + kKeyboardMargin == kKeyboardStripTop);
    // A field just clear of the strip stays, and one a pixel under that line lifts by one.
    CHECK(stripLift(100, kKeyboardStripTop - kKeyboardMargin) == 0);
    CHECK(stripLift(100, kKeyboardStripTop - kKeyboardMargin + 1) == 1);
    // A field near the top (a search box under the logo at rows 60 to 100) doesn't lift.
    CHECK(stripLift(60, 100) == 0);
    // The cap is still what the keys hide: 250 rows, not the strip's 290.
    CHECK(stripLift(470, 700) == 250);
    // A field taller than the room keeps its top under the top bar.
    CHECK(stripLift(40, 440) == 8);
    // weather.gov's ZIP box at rows 162 to 188 lifts 10 with no room for suggestions, so a list under
    // it is behind the strip. With the room it goes up to the top bar, leaving the rows down to the
    // strip for the list.
    auto roomLift = [](int top, int bottom) {
        return keyboardLift(top, bottom, keyboardEdge(true), kKeyboardMargin + kSuggestRoom, kTopBar, 480, kKeyboardTop);
    };
    CHECK(stripLift(162, 188) == 10);
    CHECK(roomLift(162, 188) == 162 - kTopBar);
    CHECK(kKeyboardStripTop - (188 - roomLift(162, 188)) >= 100);
    // A box well up the page lifts only as far as the room needs.
    CHECK(roomLift(40, 60) == 60 + kKeyboardMargin + kSuggestRoom - kKeyboardStripTop);
    // A field above the keys with room to spare leaves the page alone, and so does one that's just clear.
    CHECK(lift(60, 100) == 0);
    CHECK(lift(180, kKeyboardTop - kKeyboardMargin) == 0);
    // One pixel under that line lifts by one.
    CHECK(lift(180, kKeyboardTop - kKeyboardMargin + 1) == 1);
    // A field low on the screen goes up until its bottom is the margin above the keys.
    CHECK(lift(380, 420) == 420 + kKeyboardMargin - kKeyboardTop);
    // A field behind the keys, with its top under the keys too.
    CHECK(near(lift(300, 340), 122));
    // A tall field keeps its top under the top bar: a 400 px box starting at 40 only lifts 8.
    CHECK(lift(40, 440) == 8);
    // A field already under the top bar can't lift at all.
    CHECK(lift(kTopBar, 400) == 0);
    // Past the bottom of the screen the lift stops at what the keys hide, so no blank shows.
    CHECK(lift(470, 700) == 250);
    CHECK(keyboardLift(470, 700, kKeyboardTop, kKeyboardMargin, kTopBar, 480) == 250);
    // No keyboard top at all, or an empty field box above the keys, gets none.
    CHECK(keyboardLift(0, 0, kKeyboardTop, kKeyboardMargin, kTopBar, 480) == 0);

    // A lifted page's box is the same box, higher, with the drop and the bars as they were.
    auto fit = gamePadPageBox(854, 480, kTopBar, kToolbar, false, false, kTopBar);
    CHECK((liftPageBox(fit, 100) == Box { 0, kTopBar - 100, 854, 480 }));
    CHECK((liftPageBox(fit, 0) == fit));
    auto between = gamePadPageBox(854, 480, kTopBar, kToolbar, false, true);
    CHECK((liftPageBox(between, 40.4) == Box { 0, kTopBar - 40, 854, 398 }));

    // A page that can't scroll further, scrolled to its end: the field's rows are what's on the
    // screen, so the lift comes out the same as for any page, with no scroll range to spend.
    CHECK(near(lift(400, 440), 222));

    // The motion eases to the target in 250 ms, and back to nothing the same way.
    LiftMotion motion;
    motion.to(100, 1000);
    CHECK(near(motion.value(1000), 0));
    CHECK(motion.moving(1100));
    double mid = motion.value(1125);
    CHECK(mid > 50 && mid < 100);
    CHECK(near(motion.value(1250), 100));
    CHECK(near(motion.value(5000), 100));
    CHECK(!motion.moving(1250));
    // Closing before it arrived starts from where it was.
    LiftMotion early;
    early.to(100, 0);
    double at = early.value(100);
    early.to(0, 100);
    CHECK(near(early.value(100), at));
    CHECK(early.value(200) < at && early.value(200) > 0);
    CHECK(near(early.value(400), 0));
    // The same target again doesn't restart it.
    LiftMotion same;
    same.to(80, 0);
    double before = same.value(100);
    same.to(80, 100);
    CHECK(near(same.value(100), before));
    // Scrolled and unscrolled pages give the same lift for the same field rows, and a field that
    // scrolled up out of the way needs none.
    CHECK(lift(80, 120) == 0);
}

// A stand-in for the engine's wheel scroll. A scroll with room moves the view and is handled. One
// with none is not handled, and the engine's fallback then moves the view by fallback times the
// asked move: 1 is the way it should go, -1 the way it went before the fix.
struct WheelEngine {
    int position { 0 };
    int visible { 720 };
    int content { 5000 };
    int fallback { 1 };
    // Scrolls that took the view the other way, and the most it was ever off from where it began.
    int opposite { 0 };

    ScrollAxis axis() const { return { position, visible, content }; }
    int range() const { return std::max(0, content - visible); }
    void scroll(int asked)
    {
        if (!asked)
            return;
        bool room = asked > 0 ? position < range() : position > 0;
        int by = room ? asked : fallback * asked;
        int before = position;
        position = std::clamp(position + by, 0, range());
        if (scrollOutcome(asked, before, position) == ScrollOutcome::Opposite)
            ++opposite;
    }
};

// One finger drag on the page of a view 1280 page px across on a screen 854 px across: the finger
// moves dy GamePad pixels in steps, the page at topDrop under the top bar, as scrollGamePad and
// scrollPage take it. With guard the engine is only asked for a move it has room for.
static void dragSteps(WheelEngine& engine, double& drop, double dy, int steps, bool guard)
{
    double carried = 0;
    for (int step = 0; step < steps; ++step) {
        double move = dragScroll(0, dy / steps, false).y;
        auto taken = takeTopDrop(drop, 64, move, engine.position <= 0);
        drop = taken.drop;
        carried += taken.rest * 1280 / 854;
        int whole = static_cast<int>(carried);
        carried -= whole;
        if (guard)
            whole = static_cast<int>(scrollWithRoom({ 0, static_cast<double>(whole) }, { }, engine.axis()).y);
        engine.scroll(whole);
    }
}

static void edges()
{
    CHECK(!scrollHasRoom({ 0, 720, 5000 }, 0));
    CHECK(scrollHasRoom({ 0, 720, 5000 }, 5));
    CHECK(!scrollHasRoom({ 0, 720, 5000 }, -5));
    CHECK(scrollHasRoom({ 100, 720, 5000 }, -5) && scrollHasRoom({ 100, 720, 5000 }, 5));
    CHECK(!scrollHasRoom({ 4280, 720, 5000 }, 5));
    CHECK(scrollHasRoom({ 4280, 720, 5000 }, -5));
    // A page that fits has no room either way, and one the engine hasn't measured is left to it.
    CHECK(!scrollHasRoom({ 0, 720, 700 }, 5) && !scrollHasRoom({ 0, 720, 700 }, -5));
    CHECK(!scrollHasRoom({ 0, 720, 720 }, 5));
    CHECK(scrollHasRoom({ 0, 0, 0 }, 5) && scrollHasRoom({ 0, 720, 0 }, -5));
    auto move = scrollWithRoom({ 3, -4 }, { 3, 1280, 1283 }, { 0, 720, 5000 });
    CHECK(near(move.x, 0) && near(move.y, 0));
    move = scrollWithRoom({ -3, 4 }, { 3, 1280, 1283 }, { 0, 720, 5000 });
    CHECK(near(move.x, -3) && near(move.y, 4));
    CHECK(scrollOutcome(0, 5, 5) == ScrollOutcome::Nothing);
    CHECK(scrollOutcome(10, 5, 15) == ScrollOutcome::Moved);
    CHECK(scrollOutcome(-10, 15, 5) == ScrollOutcome::Moved);
    CHECK(scrollOutcome(10, 5, 5) == ScrollOutcome::Stuck);
    CHECK(scrollOutcome(10, 15, 5) == ScrollOutcome::Opposite);
    CHECK(scrollOutcome(-10, 5, 15) == ScrollOutcome::Opposite);
}

// A finger dragging down at the top of a page that has just loaded asks the view to go up past its
// start. The engine can't, and its fallback used to send the view down instead.
static void dragAtTheTop()
{
    for (bool guard : { false, true }) {
        WheelEngine engine;
        double drop = 64;
        engine.fallback = -1;
        dragSteps(engine, drop, 200, 20, guard);
        // Before: the view jumped down the page against the finger and back, a sample at a time.
        // With the guard, or with the fallback going the right way, it never moves.
        CHECK(guard ? engine.opposite == 0 : engine.opposite > 5);
        CHECK(engine.position == 0 || !guard);
        // The drop was given back or kept, never passed to the page.
        CHECK(near(drop, 64));
    }
    WheelEngine fixed;
    double drop = 64;
    dragSteps(fixed, drop, 200, 20, false);
    CHECK(fixed.position == 0 && fixed.opposite == 0);
}

// Drags up while the page is still short, as when it is laying out. The view can't go anywhere then,
// the content grows, and the next drag goes down from the top.
static void dragWhileGrowing()
{
    for (bool guard : { false, true }) {
        WheelEngine engine;
        engine.fallback = -1;
        engine.content = 700;
        double drop = 64;
        for (int drag = 0; drag < 3; ++drag)
            dragSteps(engine, drop, -200, 20, guard);
        CHECK(engine.position == 0);
        CHECK(near(drop, 0));
        engine.content = 5000;
        dragSteps(engine, drop, -200, 20, guard);
        CHECK(engine.position > 250);
        int placed = engine.position;
        // A drag down after it goes back up the page by as much as the finger moved, no more.
        dragSteps(engine, drop, 100, 10, guard);
        CHECK(engine.position < placed && engine.position >= placed - 160);
    }
}

// A page let go of mid-drag glides on and meets the end. Each frame it pushed into the end was a
// scroll the engine took as unhandled, and the view went back the other way each time.
static void flingIntoTheEnd()
{
    for (bool guard : { false, true }) {
        WheelEngine engine;
        engine.fallback = -1;
        engine.position = engine.range() - 300;
        double fling = 40;
        for (int frame = 0; frame < 60; ++frame) {
            double pixels = fling * 1280 / 854;
            int whole = static_cast<int>(pixels);
            if (guard)
                whole = static_cast<int>(scrollWithRoom({ 0, static_cast<double>(whole) }, { }, engine.axis()).y);
            engine.scroll(whole);
            fling *= 0.94;
        }
        CHECK(guard ? engine.opposite == 0 && engine.position == engine.range() : engine.opposite > 5);
    }
    // At the bottom itself, a push into it moves nothing.
    WheelEngine bottom;
    bottom.fallback = -1;
    bottom.position = bottom.range();
    for (int frame = 0; frame < 30; ++frame)
        bottom.scroll(static_cast<int>(scrollWithRoom({ 0, 12 }, { }, bottom.axis()).y));
    CHECK(bottom.position == bottom.range());
}

// A finger that reverses mid-drag turns the view around at once, with the drop given back only at
// the top.
static void dragReversal()
{
    WheelEngine engine;
    double drop = 64;
    dragSteps(engine, drop, -300, 30, true);
    int down = engine.position;
    CHECK(near(drop, 0) && down > 300);
    dragSteps(engine, drop, 60, 6, true);
    CHECK(engine.position < down && engine.position > down - 100);
    CHECK(near(drop, 0));
    dragSteps(engine, drop, 600, 30, true);
    CHECK(engine.position == 0);
    CHECK(drop > 0 && drop <= 64);
}

// A drag let go of glides at the lift speed with GAMEPAD_BISCOTTI_WEB_FLING on, the way the drag scrolled,
// and at the last step with it off. A stylus that slowed in its last loop still glides on its lift
// speed, and one held still before the lift, lift speed 0, doesn't.
static void releaseFlings()
{
    ScrollMove lastStep { 0, -1 };
    auto lift = releaseFling(lastStep, 0, 12, true, false);
    CHECK(near(lift.x, 0) && near(lift.y, -12));
    CHECK(near(releaseFling(lastStep, 0, 12, true, true).y, 12));
    auto old = releaseFling(lastStep, 0, 12, false, false);
    CHECK(near(old.y, -1));
    CHECK(std::hypot(lift.x, lift.y) >= 3 && std::hypot(old.x, old.y) < 3);
    auto held = releaseFling({ 0, -5 }, 0, 0, true, false);
    CHECK(near(held.x, 0) && near(held.y, 0));
    // The glide from 12 px a frame, at 0.94 a frame until under 3: 23 frames and about 147 px.
    double y = 12, gone = 0;
    int frames = 0;
    while (y >= 3) {
        gone += y;
        y *= 0.94;
        ++frames;
    }
    CHECK(frames == 23 && gone > 140 && gone < 155);
}

// A held stick speeds up after its steady frames and stops at the cap however long it's held.
static void heldStick()
{
    CHECK(near(heldStickSpeed(0), 16) && near(heldStickSpeed(40), 16));
    CHECK(near(heldStickSpeed(55), 20));
    CHECK(heldStickSpeed(100) > 20 && heldStickSpeed(100) < 64);
    CHECK(near(heldStickSpeed(300), 64));
    CHECK(near(heldStickSpeed(100000), 64));
}

int main()
{
    releaseFlings();
    touchPoint();
    directions();
    stickAndDragAgainstEngine();
    pageEnds();
    pageBox();
    pageScale();
    topDrop();
    bottomLift();
    indicators();
    fade();
    barDrag();
    keyboardLifting();
    edges();
    dragAtTheTop();
    dragWhileGrowing();
    flingIntoTheEnd();
    dragReversal();
    heldStick();
    if (failures)
        fprintf(stderr, "%d checks failed\n", failures);
    else
        printf("scroll-math-test: all checks pass\n");
    return failures ? 1 : 0;
}
