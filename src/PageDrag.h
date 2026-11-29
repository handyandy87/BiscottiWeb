// Whether a finger's drag on the page scrolls it or goes to the page as a mouse drag, kept apart
// from the session so the Mac can test it.
#pragma once

#include <cmath>

namespace BiscottiWeb {

// What the CSS touch-action of the element a touch starts on, and of the ones around it, leaves a
// finger to pan.
enum class TouchPan {
    // Auto or manipulation: either axis.
    Auto,
    // none, or data-gamepad-raw: neither, the page takes the finger as the mouse.
    None,
    // pan-x: sideways only.
    X,
    // pan-y: up and down only.
    Y,
};

// Where a touch went down, as far as the engine can say.
struct DragStart {
    TouchPan pan { TouchPan::Auto };
    // Whether the scroller under the finger, or the page around it, has room to move along each
    // axis. Room that isn't known counts as room.
    bool roomX { true };
    bool roomY { true };
    // On text, where a drag never selects, so it scrolls.
    bool onText { false };
};

enum class DragUse {
    Scroll,
    // mousedown where the finger went down, mousemove as it goes and mouseup at the lift.
    Page,
};

// on is BISCOTTI_WEB_DRAG_PAGE, dx and dy how far the finger had gone from where it went down when
// the touch became a drag. A drag goes along the axis it went furthest on, sideways on a tie.
inline DragUse dragUse(bool on, const DragStart& start, double dx, double dy)
{
    if (!on)
        return DragUse::Scroll;
    bool sideways = std::abs(dx) >= std::abs(dy);
    switch (start.pan) {
    case TouchPan::None:
        return DragUse::Page;
    case TouchPan::X:
        return sideways ? DragUse::Scroll : DragUse::Page;
    case TouchPan::Y:
        return sideways ? DragUse::Page : DragUse::Scroll;
    case TouchPan::Auto:
        break;
    }
    if (start.onText)
        return DragUse::Scroll;
    return (sideways ? start.roomX : start.roomY) ? DragUse::Scroll : DragUse::Page;
}

inline const char* dragUseName(DragUse use)
{
    return use == DragUse::Page ? "page" : "scroll";
}

} // namespace BiscottiWeb
