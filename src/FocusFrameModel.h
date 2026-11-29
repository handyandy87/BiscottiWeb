// The frame the D-pad moves between links, NodeFrameFocused: where it goes on each screen around the
// element with focus, as the page scrolls and zooms under it, and when it plays In and Out. Plain
// numbers, so the Mac checks it.

#pragma once

#include "ScrollMath.h"

#include <algorithm>

namespace BiscottiWeb {

// The focused element in view pixels, at the page's scale and less its scroll, as the engine's
// focusedRect gives it.
struct ViewRect {
    int x { 0 };
    int y { 0 };
    int width { 0 };
    int height { 0 };
    bool operator==(const ViewRect&) const = default;
};

// Where the frame goes on a screen: its middle and the element's size there.
struct FramePlace {
    double x { 0 };
    double y { 0 };
    double width { 0 };
    double height { 0 };
};

// The part of the element the view shows, on the screen whose page box is box. False when none of it
// shows, so a link scrolled away has no frame over the bars.
inline bool placeFrame(const ViewRect& element, int viewWidth, int viewHeight, const Box& box, FramePlace& place)
{
    if (viewWidth <= 0 || viewHeight <= 0 || box.width <= 0 || box.height <= 0)
        return false;
    int left = std::max(element.x, 0);
    int top = std::max(element.y, 0);
    int right = std::min(element.x + element.width, viewWidth);
    int bottom = std::min(element.y + element.height, viewHeight);
    if (right <= left || bottom <= top)
        return false;
    double sx = static_cast<double>(box.width) / viewWidth;
    double sy = static_cast<double>(box.height) / viewHeight;
    place.width = (right - left) * sx;
    place.height = (bottom - top) * sy;
    place.x = box.x + left * sx + place.width / 2;
    place.y = box.y + top * sy + place.height / 2;
    return true;
}

// The layout's frame is drawn for a 30x40 element: its window's width and height less those are what
// it adds around one, in TV pixels, and the GamePad gets them at its own scale.
constexpr double kFrameNodeWidth = 30;
constexpr double kFrameNodeHeight = 40;

inline double frameSize(double elementSize, double animated, double node, double screenScale)
{
    return elementSize + (animated - node) * screenScale;
}

class FocusFrameTimer {
public:
    // How long In and Out run, in the browser's 60 frames a second.
    FocusFrameTimer(double inFrames, double outFrames)
        : m_inFrames(inFrames)
        , m_outFrames(outFrames)
    {
    }

    // Once a loop: the element with focus, have false for none; whether the D-pad was pressed since
    // the last loop; and whether a touch on the page began. A press that lands focus somewhere new
    // plays In there; with no press the frame follows its element as it scrolls and zooms. Losing
    // focus or a touch plays Out where it was. True when In starts.
    bool update(bool have, const ViewRect& rect, bool pressed, bool touched, double now)
    {
        if (m_shown && (touched || !have)) {
            m_shown = false;
            m_start = now;
            return false;
        }
        if (!have || touched)
            return false;
        bool in = pressed && (!m_shown || !(rect == m_rect));
        if (in) {
            m_shown = true;
            m_start = now;
        }
        if (m_shown)
            m_rect = rect;
        return in;
    }

    struct Pose {
        bool drawn { false };
        // Out, not In.
        bool out { false };
        double frame { 0 };
        ViewRect rect;
    };

    Pose pose(double now) const
    {
        Pose pose;
        double frame = (now - m_start) * 60 / 1000;
        if (m_start < 0 || frame < 0 || (!m_shown && frame >= m_outFrames))
            return pose;
        pose.drawn = true;
        pose.out = !m_shown;
        pose.frame = std::min(frame, m_shown ? m_inFrames : m_outFrames);
        pose.rect = m_rect;
        return pose;
    }

    bool shown() const { return m_shown; }

private:
    double m_inFrames;
    double m_outFrames;
    bool m_shown { false };
    double m_start { -1 };
    ViewRect m_rect;
};

} // namespace BiscottiWeb
