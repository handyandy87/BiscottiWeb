// Where the console browser's DropdownList puts a <select>'s options on the GamePad and how it
// moves, the parts that need nothing of the console: up to five BtnDropdownList rows 70 px apart in
// a window about the middle, scrolled a whole row at a time, the scroll bar at the window's right
// with a thumb that can be dragged, the edges along the top and bottom of the rows that scroll the
// list while a touch rests on them, and the cursor skipping what can't be picked.
#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace BiscottiWeb {

struct ListBox {
    int x { 0 };
    int y { 0 };
    int width { 0 };
    int height { 0 };
    bool contains(int px, int py) const { return px >= x && px < x + width && py >= y && py < y + height; }
    bool empty() const { return width <= 0 || height <= 0; }
};

// What a touch on the list lands on.
enum class ListSpot {
    Outside,
    Window,
    Row,
    EdgeTop,
    EdgeBottom,
    Bar,
};

class DropdownGeometry {
public:
    // The layout's numbers on the 854x480 GamePad. The rows' middles sit 28 px left of the screen's,
    // B_Btn is 380 wide, B_Window 453 wide and 10 px taller than its rows, B_MaskT and B_MaskB
    // 22 px tall, and the bar's part 185 px right of the middle with a 330 px track at its `0` pose
    // and a 40x56 thumb.
    static constexpr int kRows = 5;
    static constexpr int kPitch = 70;
    static constexpr int kCenterX = 427;
    static constexpr int kCenterY = 240;
    static constexpr int kRowShift = -28;
    static constexpr int kRowsWidth = 380;
    static constexpr int kWindowWidth = 453;
    static constexpr int kWindowExtra = 10;
    static constexpr int kEdge = 22;
    static constexpr int kBarX = 185;
    static constexpr int kTrack = 330;
    static constexpr int kBarWidth = 40;
    static constexpr int kThumb = 56;

    explicit DropdownGeometry(int count)
        : m_count(std::max(0, count))
        , m_rows(std::min(m_count, kRows))
    {
    }

    int count() const { return m_count; }
    int rows() const { return m_rows; }
    bool scrolls() const { return m_count > m_rows; }
    int maxTop() const { return m_count - m_rows; }
    int clampTop(int top) const { return std::clamp(top, 0, maxTop()); }

    int rowX() const { return kCenterX + kRowShift; }
    // The middle of the row'th row showing.
    int rowY(int row) const { return kCenterY + (2 * row - m_rows + 1) * kPitch / 2; }
    ListBox rowsBox() const { return { rowX() - kRowsWidth / 2, kCenterY - m_rows * kPitch / 2, kRowsWidth, m_rows * kPitch }; }
    ListBox window() const
    {
        int height = m_rows * kPitch + kWindowExtra;
        return { kCenterX - kWindowWidth / 2, kCenterY - height / 2, kWindowWidth, height };
    }
    // Empty while the list can't scroll.
    ListBox bar() const
    {
        if (!scrolls())
            return { };
        return { kCenterX + kBarX - kBarWidth / 2, kCenterY - kTrack / 2, kBarWidth, kTrack };
    }
    // The thumb's middle with the first row showing at top.
    double thumbY(int top) const
    {
        double travel = scrolls() ? static_cast<double>(clampTop(top)) / maxTop() : 0;
        return kCenterY - kTrack / 2.0 + kThumb / 2.0 + (kTrack - kThumb) * travel;
    }
    // The first row showing with the thumb dragged so its middle is at y.
    int topForThumb(int y) const
    {
        if (!scrolls())
            return 0;
        double travel = (y - (kCenterY - kTrack / 2.0 + kThumb / 2.0)) / (kTrack - kThumb);
        return clampTop(static_cast<int>(std::lround(travel * maxTop())));
    }

    // The option under a point with the first row showing at top, -1 for none.
    int indexAt(int top, int x, int y) const
    {
        auto box = rowsBox();
        if (!box.contains(x, y))
            return -1;
        int index = clampTop(top) + (y - box.y) / kPitch;
        return index < m_count ? index : -1;
    }

    ListSpot spot(int top, int x, int y) const
    {
        if (bar().contains(x, y))
            return ListSpot::Bar;
        auto box = rowsBox();
        if (box.contains(x, y)) {
            if (y < box.y + kEdge && clampTop(top) > 0)
                return ListSpot::EdgeTop;
            if (y >= box.y + box.height - kEdge && clampTop(top) < maxTop())
                return ListSpot::EdgeBottom;
            return ListSpot::Row;
        }
        return window().contains(x, y) ? ListSpot::Window : ListSpot::Outside;
    }

    // The first row to show so index shows, moving as little as it takes.
    int topShowing(int index, int top) const
    {
        top = clampTop(top);
        if (index < 0)
            return top;
        if (index < top)
            return index;
        if (index >= top + m_rows)
            return clampTop(index - m_rows + 1);
        return top;
    }

private:
    int m_count;
    int m_rows;
};

// The next option that can be picked from index that way, or index itself at the end.
inline int nextPickable(const std::vector<bool>& pickable, int index, int direction)
{
    for (int next = index + direction; next >= 0 && next < static_cast<int>(pickable.size()); next += direction) {
        if (pickable[next])
            return next;
    }
    return index;
}

// The option the cursor starts on: the chosen one, or the first that can be picked.
inline int firstCursor(const std::vector<bool>& pickable, int chosen)
{
    if (chosen >= 0 && chosen < static_cast<int>(pickable.size()) && pickable[chosen])
        return chosen;
    return nextPickable(pickable, -1, 1) >= 0 ? nextPickable(pickable, -1, 1) : -1;
}

// A touch resting on an edge scrolls a row once it has rested kDelayMs, then a row every
// kRepeatMs, so a quick tap there still picks the row under it.
class EdgeScroll {
public:
    static constexpr double kDelayMs = 300;
    static constexpr double kRepeatMs = 150;

    // The rows to scroll this frame, -1 up, 1 down or 0, for a touch on spot at now.
    int step(ListSpot spot, double now)
    {
        int direction = spot == ListSpot::EdgeTop ? -1 : spot == ListSpot::EdgeBottom ? 1 : 0;
        if (direction != m_direction) {
            m_direction = direction;
            m_since = now;
            m_steps = 0;
            return 0;
        }
        if (!direction || now - m_since < kDelayMs + m_steps * kRepeatMs)
            return 0;
        ++m_steps;
        return direction;
    }
    void stop()
    {
        m_direction = 0;
        m_steps = 0;
    }
    // Whether it has scrolled the list since the touch came onto the edge, so its lift picks nothing.
    bool scrolled() const { return m_steps > 0; }

private:
    int m_direction { 0 };
    double m_since { 0 };
    int m_steps { 0 };
};

} // namespace BiscottiWeb
