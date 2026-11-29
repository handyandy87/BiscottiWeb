// The arithmetic behind scrolling a page on the GamePad, apart from the console's headers so the Mac
// tests build it: how a drag and the stick turn into a scroll, how wide a page is laid out, where the
// page goes between the bars or under them, and where the scroll indicators sit and how they fade.

#pragma once

#include "GamePadGestures.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace BiscottiWeb {

// A scroll in GamePad pixels. Positive x and y move the view right and down the page, so the page's
// content goes left and up on the screen.
struct ScrollMove {
    double x { 0 };
    double y { 0 };
};

// A finger that moved dx, dy GamePad pixels since the last sample. As it is, the content follows
// the finger, so the view goes against it. Inverted, the view goes with the finger and the content
// against it.
inline ScrollMove dragScroll(double dx, double dy, bool invert)
{
    double sign = invert ? 1 : -1;
    return { sign * dx, sign * dy };
}

// The glide a page let go of mid-drag starts with, in GamePad pixels a frame. With useLift it's the
// finger's speed as it lifted, liftX, liftY in GamePad pixels a frame, turned into a scroll the way a
// drag is. Without, it's the drag's last step.
inline ScrollMove releaseFling(ScrollMove lastStep, double liftX, double liftY, bool useLift, bool invert)
{
    return useLift ? dragScroll(liftX, liftY, invert) : lastStep;
}

// The stick at x, y, the way VPAD gives it with up positive. The view goes the way it's pushed, as
// in every browser: pushed up, it goes up the page and the content comes down, and pushed right it
// goes right. A finger going down does the same to the view, so a stick pushed up and a finger
// dragged down scroll the same way.
inline ScrollMove stickScroll(double x, double y)
{
    return { x, -y };
}

// The left stick all the way over scrolls kStickSpeed GamePad pixels a frame. Held over for more
// than kStickSteadyFrames in one direction, it speeds up by kStickSpeedUp every kStickSpeedUpFrames,
// up to kStickSpeedMax.
constexpr double kStickSpeed = 16;
constexpr int kStickSteadyFrames = 40;
constexpr double kStickSpeedUp = 1.25;
constexpr double kStickSpeedUpFrames = 15;
constexpr double kStickSpeedMax = 64;

// The speed in GamePad pixels a frame of a stick held all the way over for steadyFrames frames.
inline double heldStickSpeed(int steadyFrames)
{
    if (steadyFrames <= kStickSteadyFrames)
        return kStickSpeed;
    double speed = kStickSpeed * std::pow(kStickSpeedUp, (steadyFrames - kStickSteadyFrames) / kStickSpeedUpFrames);
    return std::min(speed, kStickSpeedMax);
}

// Where a scroll takes the view, for the log: a positive y is down the page and a positive x right.
inline const char* viewHeading(double x, double y)
{
    if (y)
        return y < 0 ? (x ? (x < 0 ? "up and left" : "up and right") : "up")
                     : (x ? (x < 0 ? "down and left" : "down and right") : "down");
    return x ? (x < 0 ? "left" : "right") : "nowhere";
}

// A drag of dy pixels on a scroll bar whose thumb travels travel pixels from end to end: the thumb
// follows the finger and the content scrolls in proportion, from where it was at the touch.
inline float barDragScroll(float startScroll, float dy, float travel, float maxScroll)
{
    if (travel <= 0 || maxScroll <= 0)
        return std::clamp(startScroll, 0.0f, std::max(0.0f, maxScroll));
    return std::clamp(startScroll + dy * maxScroll / travel, 0.0f, maxScroll);
}

struct Box {
    int x { 0 };
    int y { 0 };
    int width { 0 };
    int height { 0 };
    bool operator==(const Box&) const = default;
};

// BISCOTTI_WEB_PAGE_BETWEEN_BARS as env.txt gives it: 1 puts the page between the bars, anything
// else or nothing leaves it under them, the way the console browser draws it.
inline bool pageBetweenBars(const char* value)
{
    return value && value[0] == '1' && !value[1];
}

// The console browser lays a page out 980 px wide, 854 / 980 of a page pixel to a GamePad pixel at
// the fit. The page zoom that gives a view viewWidth across that layout width: value is
// BISCOTTI_WEB_LAYOUT_WIDTH, a width from 320 to 4096, or 0 for the view's own width with no zoom.
constexpr int kStockLayoutWidth = 980;

inline double pageLayoutZoom(int viewWidth, const char* value)
{
    int width = kStockLayoutWidth;
    if (value && *value) {
        char* end = nullptr;
        long asked = std::strtol(value, &end, 10);
        if (*end || asked == 0)
            return 1;
        if (asked >= 320 && asked <= 4096)
            width = static_cast<int>(asked);
    }
    return viewWidth > 0 ? static_cast<double>(viewWidth) / width : 1;
}

// BISCOTTI_WEB_PAGE_BELOW_BAR: anything but 0 starts a page under the bars at the top bar's bottom.
inline bool pageBelowTopBar(const char* value)
{
    return !value || value[0] != '0' || value[1];
}

// How far down the GamePad a page under the bars starts, from topBar at the top of the page to 0.
// A scroll of dy GamePad pixels down takes up the drop before the page itself moves, and one up gives
// it back once the page can't go any higher. What's left of dy goes to the page.
struct TopDrop {
    double drop { 0 };
    double rest { 0 };
};

inline TopDrop takeTopDrop(double drop, int topBar, double dy, bool pageAtTop)
{
    if (dy > 0) {
        double taken = std::min(dy, drop);
        return { drop - taken, dy - taken };
    }
    if (dy < 0 && pageAtTop) {
        double given = std::min(-dy, std::max(0.0, topBar - drop));
        return { drop + given, dy + given };
    }
    return { drop, dy };
}

// How far up the GamePad a page under the bars can go past the end of its scroll, so its last rows
// show above the toolbar: the page drawn from row pageTop to pageBottom, unlifted, over a toolbar
// whose top is toolbarTop, 0 with the toolbar away. A page shorter than its view has only its
// content's bottom to bring up, not the blank under it.
inline double bottomLiftRoom(int pageTop, int pageBottom, int toolbarTop, int viewHeight, int contentHeight)
{
    if (toolbarTop <= 0 || pageBottom <= toolbarTop)
        return 0;
    double over = pageBottom - toolbarTop;
    if (viewHeight > 0 && contentHeight > 0 && contentHeight < viewHeight)
        over -= static_cast<double>(viewHeight - contentHeight) * (pageBottom - pageTop) / viewHeight;
    return std::max(0.0, over);
}

// The bottom's counterpart of takeTopDrop: a scroll of dy GamePad pixels down at the page's end
// lifts it up to room, and one up lowers it back before the page itself moves. What's left of dy
// goes to the page.
struct BottomLift {
    double lift { 0 };
    double rest { 0 };
};

inline BottomLift takeBottomLift(double lift, double room, double dy, bool pageAtEnd)
{
    lift = std::clamp(lift, 0.0, std::max(0.0, room));
    if (dy > 0 && pageAtEnd) {
        double taken = std::min(dy, room - lift);
        return { lift + taken, dy - taken };
    }
    if (dy < 0) {
        double given = std::min(-dy, lift);
        return { lift - given, dy + given };
    }
    return { lift, dy };
}

// The page as the GamePad can reach it, for the log and the tests: drawn (in GamePad pixels,
// unlifted) a view viewHeight tall over contentHeight of page, with the toolbar's top at toolbarTop.
// The area is what shows from the page's top down to the toolbar. maxScroll is how far down the page
// the area's top gets with the lift, in view pixels, and hidden is what of the page's end stays under
// the toolbar at the end of the scroll, with the lift and without it.
struct PageExtent {
    int areaWidth { 0 };
    int areaHeight { 0 };
    double lift { 0 };
    int maxScroll { 0 };
    int hidden { 0 };
    int hiddenUnlifted { 0 };
};

inline PageExtent gamePadPageExtent(const Box& drawn, int toolbarTop, int viewHeight, int contentHeight)
{
    PageExtent extent;
    if (drawn.width <= 0 || drawn.height <= 0 || viewHeight <= 0)
        return extent;
    int bottom = drawn.y + drawn.height;
    int top = std::max(0, drawn.y);
    extent.areaWidth = drawn.width;
    extent.areaHeight = std::max(0, std::min(bottom, toolbarTop) - top);
    extent.lift = bottomLiftRoom(drawn.y, bottom, toolbarTop, viewHeight, contentHeight);
    double perRow = static_cast<double>(viewHeight) / drawn.height;
    // The page's last row on the GamePad at the end of the scroll, unlifted.
    double end = contentHeight < viewHeight ? drawn.y + contentHeight / perRow : bottom;
    double under = std::max(0.0, end - toolbarTop);
    extent.hiddenUnlifted = static_cast<int>(under * perRow + 0.5);
    extent.hidden = static_cast<int>(std::max(0.0, under - extent.lift) * perRow + 0.5);
    extent.maxScroll = std::max(0, contentHeight - viewHeight) + static_cast<int>(extent.lift * perRow + 0.5);
    return extent;
}

// Where the page goes on the GamePad: under the top bar and over the toolbar, or down to the bottom
// while the toolbar is slid away. Without betweenBars, the whole screen with the bars over the page,
// moved down by drop and running that far off the bottom.
inline Box gamePadPageBox(int screenWidth, int screenHeight, int topBar, int toolbar, bool toolbarHidden, bool betweenBars, int drop = 0)
{
    if (!betweenBars)
        return { 0, drop, screenWidth, screenHeight };
    int bottom = toolbarHidden ? screenHeight : screenHeight - toolbar;
    return { 0, topBar, screenWidth, std::max(0, bottom - topBar) };
}

// What the Screen makes of a page box: the page as big as it fits inside, centered, a box that's
// within a pixel of the page's shape taken whole.
inline Box fitPage(const Box& box, int pageWidth, int pageHeight)
{
    if (box.width <= 0 || box.height <= 0 || pageWidth <= 0 || pageHeight <= 0)
        return { };
    float scale = std::min(static_cast<float>(box.width) / pageWidth, static_cast<float>(box.height) / pageHeight);
    int width = std::max(1, static_cast<int>(pageWidth * scale + 0.5f));
    int height = std::max(1, static_cast<int>(pageHeight * scale + 0.5f));
    if (box.width - width <= 1)
        width = box.width;
    if (box.height - height <= 1)
        height = box.height;
    return { box.x + (box.width - width) / 2, box.y + (box.height - height) / 2, width, height };
}

// One scroll indicator along an edge of the page as it shows on a screen. A page that fits on that
// axis gets none.
struct IndicatorPlace {
    bool shown { false };
    // The window's middle and size, in the screen's pixels.
    float centerX { 0 };
    float centerY { 0 };
    float width { 0 };
    float height { 0 };
    // At the start or the end of what it can scroll.
    bool atStart { false };
    bool atEnd { false };
};

// The scroll on one axis, in view pixels: where the part showing starts, how long it is, and how
// long the page is.
struct ScrollAxis {
    int position { 0 };
    int visible { 0 };
    int content { 0 };
};

// Whether the view can go delta view pixels (positive down or right) further on one axis. An axis
// the engine hasn't measured yet (no view or no content size) is taken as able, since the engine
// decides then. A page that fits has no room either way, and one at an end has none past it.
inline bool scrollHasRoom(const ScrollAxis& axis, double delta)
{
    if (!delta)
        return false;
    if (axis.visible <= 0 || axis.content <= 0)
        return true;
    int range = axis.content - axis.visible;
    if (range <= 0)
        return false;
    return delta > 0 ? axis.position < range : axis.position > 0;
}

// A scroll with each axis that has no room left out. The engine takes a scroll it can't move as
// not handled, so a move into an end is never sent.
inline ScrollMove scrollWithRoom(ScrollMove move, const ScrollAxis& x, const ScrollAxis& y)
{
    return { scrollHasRoom(x, move.x) ? move.x : 0, scrollHasRoom(y, move.y) ? move.y : 0 };
}

// What a scroll of asked view pixels did to an axis that was at before and is at after.
enum class ScrollOutcome {
    Nothing,
    Moved,
    Stuck,
    Opposite,
};

inline ScrollOutcome scrollOutcome(int asked, int before, int after)
{
    if (!asked)
        return ScrollOutcome::Nothing;
    int moved = after - before;
    if (!moved)
        return ScrollOutcome::Stuck;
    return (moved > 0) == (asked > 0) ? ScrollOutcome::Moved : ScrollOutcome::Opposite;
}

// The indicator for one axis of a page shown in page (screen pixels). It runs along the right edge
// for vertical and the bottom edge otherwise, thickness across, inside the page. Its track stops
// short of the corner by thickness when the other axis has one too. Its length is the track's share
// that shows, at least minimum, and it sits along the track as far as the page is scrolled.
inline IndicatorPlace placeIndicator(const Box& page, const ScrollAxis& axis, bool vertical, bool otherShown, float thickness, float minimum)
{
    IndicatorPlace place;
    if (axis.visible <= 0 || axis.content <= axis.visible || page.width <= 0 || page.height <= 0)
        return place;
    float track = (vertical ? page.height : page.width) - (otherShown ? thickness : 0);
    if (track <= 0)
        return place;
    float length = std::clamp(track * axis.visible / axis.content, std::min(minimum, track), track);
    int range = axis.content - axis.visible;
    int position = std::clamp(axis.position, 0, range);
    float along = (track - length) * position / range;
    place.shown = true;
    place.atStart = position <= 0;
    place.atEnd = position >= range;
    if (vertical) {
        place.width = thickness;
        place.height = length;
        place.centerX = page.x + page.width - thickness / 2;
        place.centerY = page.y + along + length / 2;
    } else {
        place.width = length;
        place.height = thickness;
        place.centerX = page.x + along + length / 2;
        place.centerY = page.y + page.height - thickness / 2;
    }
    return place;
}

// Whether a touch at x, y lands within reach of the indicators' edges of a page box: the right edge
// or the bottom one, reach pixels in.
inline bool nearIndicatorEdge(const Box& page, int x, int y, int reach)
{
    if (x < page.x || y < page.y || x >= page.x + page.width || y >= page.y + page.height)
        return false;
    return x >= page.x + page.width - reach || y >= page.y + page.height - reach;
}

// How the indicators fade, frame by frame at 60 a second: the GamePad gesture layer's.
using Present::IndicatorFade;

// The keys alone cover the bottom of the GamePad from this row down, 250 of its 480 px.
constexpr int kKeyboardTop = 230;
// With the keys alone for a page field, swkbd's panel starts higher: its strip above the keys holds
// the cursor pad, and the Copy and Paste buttons sit in it. That strip covers the page from this row.
constexpr int kKeyboardStripTop = 190;
// How far above that edge a field's bottom ends up.
constexpr int kKeyboardMargin = 12;
// The room left under a single-line field on top of that, for the list of suggestions a page shows
// under it as it's typed in: about five rows of a list.
constexpr int kSuggestRoom = 120;
// How long the page takes to lift and to settle back, in milliseconds.
constexpr double kKeyboardLiftMs = 250;

// The row from which the keyboard covers the page: the top of the strip while the keys alone are up
// for a field, the keys' top otherwise.
inline int keyboardEdge(bool keysOnly)
{
    return keysOnly ? kKeyboardStripTop : kKeyboardTop;
}

// How far the page lifts, in GamePad pixels, so a field that shows from fieldTop to fieldBottom
// (GamePad rows with the page not lifted) ends margin above edge, the row the keyboard starts
// covering from. A field that's clear of it gets none. The lift stops where the field's top would go
// under the top bar, so a field taller than the room keeps its top, and where it would show more
// than the keys hide of the screen's bottom (from keysTop down), which is blank once the page has
// moved up.
inline double keyboardLift(int fieldTop, int fieldBottom, int edge, int margin, int topBar, int screenHeight, int keysTop = kKeyboardTop)
{
    double over = fieldBottom + margin - edge;
    if (over <= 0)
        return 0;
    double most = std::max(0, fieldTop - topBar);
    double hidden = std::max(0, screenHeight - keysTop);
    return std::min({ over, most, hidden });
}

// Where a page moved up by lift goes: the same box, higher.
inline Box liftPageBox(Box box, double lift)
{
    box.y -= static_cast<int>(lift + 0.5);
    return box;
}

// The lift as it eases toward a new target over duration milliseconds, from wherever it had got to.
class LiftMotion {
public:
    explicit LiftMotion(double duration = kKeyboardLiftMs)
        : m_duration(duration)
    {
    }

    // The lift should be target from now on. The same target again changes nothing.
    void to(double target, double now)
    {
        if (target == m_to)
            return;
        m_from = value(now);
        m_to = target;
        m_since = now;
    }

    double value(double now) const
    {
        double t = m_duration > 0 ? std::clamp((now - m_since) / m_duration, 0.0, 1.0) : 1;
        double eased = 1 - (1 - t) * (1 - t) * (1 - t);
        return m_from + (m_to - m_from) * eased;
    }

    double target() const { return m_to; }
    bool moving(double now) const { return value(now) != m_to; }

private:
    double m_duration;
    double m_from { 0 };
    double m_to { 0 };
    double m_since { 0 };
};

// Where a point on the GamePad's page lands on the TV's: the same fraction of the page box on each
// axis. False for a point outside the GamePad's page or an empty box.
inline bool touchOnTv(double x, double y, const Box& gamePad, const Box& tv, double& tvX, double& tvY)
{
    if (gamePad.width <= 0 || gamePad.height <= 0 || tv.width <= 0 || tv.height <= 0)
        return false;
    double fx = (x - gamePad.x) / gamePad.width;
    double fy = (y - gamePad.y) / gamePad.height;
    if (fx < 0 || fx > 1 || fy < 0 || fy > 1)
        return false;
    tvX = tv.x + fx * tv.width;
    tvY = tv.y + fy * tv.height;
    return true;
}

} // namespace BiscottiWeb
