// The rules for reaching the top bar, Settings, History, the bookmark book, the image viewer and the
// manual from the controllers, in plain C++ so the Mac checks run them: how tall the top bar's
// buttons take a touch, what the left stick scrolls, which row a D-pad press starts on after the
// list was scrolled another way, the book's slot grid, and what Back does from the proxy page and
// in the manual.

#pragma once

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace BiscottiWeb {

// The top bar's Close, Settings, Start Page and Stop/Reload panes are 120 to 300 wide and 130 tall in
// the layout, from 98 above the screen's top to its 32nd row, and the bar is drawn about 34 tall. They take a
// touch down to this row, which is as far as a fingertip reaches from the bar, the address field and the
// page info button staying at the bar's own 32.
constexpr int kTopBarTouchHeight = 46;

// Whether a point is in a button's pane, which reaches down to limit when the pane ends above it.
inline bool topBarButtonHit(int x, int y, int width, int height, int limit, int px, int py)
{
    return px >= x && px < x + width && py >= y && py < std::max(y + height, limit);
}

// How far the left stick pushes a list at full tilt, in pixels a frame, and the part of the stick's
// travel that does nothing so a stick at rest doesn't drift.
constexpr double kListStickSpeed = 9;
constexpr double kViewerStickSpeed = 14;
constexpr double kStickDead = 0.2;

// Pixels for a stick axis over frames frames at the given full-tilt speed, with the sign of the stick.
inline double stickPixels(double stick, double frames, double speed)
{
    double tilt = std::fabs(stick);
    if (tilt <= kStickDead)
        return 0;
    double amount = (std::min(tilt, 1.0) - kStickDead) / (1 - kStickDead);
    return std::copysign(amount * speed * frames, stick);
}

// A list's scroll after the left stick's up and down: pushed down, the list moves up, as the page does.
inline float stickScrolled(float scroll, double stickY, double frames, float maxScroll)
{
    return std::clamp(scroll - static_cast<float>(stickPixels(stickY, frames, kListStickSpeed)), 0.0f, std::max(0.0f, maxScroll));
}

// The scroll that shows an item whole in the view between viewTop and viewBottom, from where it is now.
// top is where the item draws now, in screen pixels.
inline float scrollToShow(float top, float height, float viewTop, float viewBottom, float scroll, float maxScroll)
{
    if (top < viewTop)
        scroll -= viewTop - top;
    else if (top + height > viewBottom)
        scroll += top + height - viewBottom;
    return std::clamp(scroll, 0.0f, std::max(0.0f, maxScroll));
}

// Whether an item's middle is in the view.
inline bool itemShown(float top, float height, float viewTop, float viewBottom)
{
    float middle = top + height / 2;
    return middle >= viewTop && middle < viewBottom;
}

// Where a D-pad press puts a cursor over a list of items in order, shown[at] saying which are on screen.
// A cursor that's on screen goes one on in the direction; one that isn't, or none, lands on the first
// item showing. -1 when nothing shows.
inline int cursorStep(const std::vector<bool>& shown, int cursor, int direction)
{
    int count = static_cast<int>(shown.size());
    if (cursor >= 0 && cursor < count && shown[cursor])
        return std::clamp(cursor + (direction < 0 ? -1 : 1), 0, count - 1);
    for (int at = 0; at < count; ++at) {
        if (shown[at])
            return at;
    }
    return -1;
}

// The book's spread, 5 slots a page, left page first: a slot is page * 5 + row, 0 to 9.
constexpr int kBookRows = 5;
constexpr int kBookSlotsShown = 2 * kBookRows;

// Where a D-pad press puts the cursor on the spread, over the slots that hold a bookmark. Up and down
// go along the page to the next one used. Across goes to the other page's slot in the row, or the used
// one nearest the row. With no cursor, any press lands on the first slot used. The cursor stays where it
// is with nothing to go to, and -1 when no slot is used.
inline int bookCursorStep(const std::vector<bool>& used, int cursor, int across, int down)
{
    auto isUsed = [&](int slot) { return slot >= 0 && slot < kBookSlotsShown && slot < static_cast<int>(used.size()) && used[slot]; };
    if (cursor < 0 || cursor >= kBookSlotsShown || !isUsed(cursor)) {
        for (int slot = 0; slot < kBookSlotsShown; ++slot) {
            if (isUsed(slot))
                return slot;
        }
        return -1;
    }
    int page = cursor / kBookRows;
    int row = cursor % kBookRows;
    if (down) {
        for (int next = row + (down < 0 ? -1 : 1); next >= 0 && next < kBookRows; next += down < 0 ? -1 : 1) {
            if (isUsed(page * kBookRows + next))
                return page * kBookRows + next;
        }
        return cursor;
    }
    if (across) {
        int to = across < 0 ? 0 : 1;
        if (to == page)
            return cursor;
        for (int distance = 0; distance < kBookRows; ++distance) {
            for (int next : { row - distance, row + distance }) {
                if (next >= 0 && next < kBookRows && isUsed(to * kBookRows + next))
                    return to * kBookRows + next;
            }
        }
    }
    return cursor;
}

// How far a D-pad press pans the image viewer's picture, in GamePad pixels, and the held button's repeats.
constexpr int kViewerPanStep = 48;

// The proxy page's fields, to tell whether Back would throw something typed away.
struct ProxyFields {
    bool use { false };
    std::string server;
    std::string port;
    bool authentication { false };
    std::string user;
    std::string password;

    bool operator==(const ProxyFields&) const = default;
};

// Back from the proxy or the logins page asks first only when what's showing isn't what's kept.
inline bool settingsBackAsks(const ProxyFields& shown, const ProxyFields& kept)
{
    return !(shown == kept);
}

// What B does in the manual: undo the last jump while there is one, else bounce the page, and a B
// while the bounce is still playing closes the manual.
enum class ManualBack {
    Undo,
    Bounce,
    Close,
};

inline ManualBack manualBack(int depth, bool bouncing, bool fromKey, bool on)
{
    if (depth > 0)
        return ManualBack::Undo;
    return on && fromKey && bouncing ? ManualBack::Close : ManualBack::Bounce;
}

} // namespace BiscottiWeb
