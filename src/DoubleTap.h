// A double tap on the page zooms in on the block under it, and another zooms back out. This is when
// two taps make a double tap, where the zoom goes, and the point it scales around so the block lands
// across the view. Plain numbers, so the Mac checks it.

#pragma once

#include "GamePadGestures.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace BiscottiWeb {

// When two taps make a double tap: the GamePad gesture layer's, at the stock browser's 250 ms from
// one lift to the next touch and 30 px.
using Present::DoubleTap;

struct TapZoom {
    enum class Kind {
        None,
        In,
        Out,
    };
    Kind kind { Kind::None };
    double to { 0 };
};

// Pixels left either side of a block zoomed to, the stock browser's 10 across both.
constexpr double kTapZoomMargin = 5;
// The most a double tap zooms to, the stock browser's scale.
constexpr double kTapZoomMost = 1.42;

inline bool sameZoom(double a, double b)
{
    return a > 0 && b > 0 && std::abs(std::log2(a) - std::log2(b)) <= 1 / 32.0;
}

// Where a double tap takes the zoom. at is the zoom now, fit the page's fit and most the highest
// zoom. blockWidth is the block under the tap in view pixels at the zoom now, 0 for none, in a view
// viewWidth across. zoomedTo and zoomedFrom are the last double tap's zoom in and where it started,
// 0 for none. Right after a zoom in, it goes back; on a block it zooms so the block fills the width
// less the margins, up to most; and past the fit with nothing to zoom into, it goes back to the fit.
inline TapZoom tapZoom(double at, double fit, double most, double blockWidth, double viewWidth, double zoomedTo, double zoomedFrom)
{
    if (zoomedFrom > 0 && sameZoom(at, zoomedTo))
        return { TapZoom::Kind::Out, zoomedFrom };
    if (blockWidth > 0) {
        double to = std::min(std::min(most, kTapZoomMost), at * (viewWidth - 2 * kTapZoomMargin) / blockWidth);
        if (to > at && !sameZoom(to, at))
            return { TapZoom::Kind::In, to };
    }
    if (at > fit && !sameZoom(at, fit))
        return { TapZoom::Kind::Out, fit };
    return { };
}

// The point in view pixels to scale around, from the zoom at to the zoom to, so the block from
// blockX, blockWidth wide, ends up across the view: in the middle when it fits, otherwise with the
// tapped point where it was but no gap at either side. Zooming out, the tapped point stays put.
inline double tapZoomAnchor(double at, double to, double blockX, double blockWidth, double tapX, double viewWidth)
{
    double ratio = to / at;
    if (ratio <= 1 || std::abs(1 - ratio) < 1e-6 || blockWidth <= 0)
        return tapX;
    double width = blockWidth * ratio;
    double left;
    if (width <= viewWidth - 2 * kTapZoomMargin)
        left = (viewWidth - width) / 2;
    else
        left = std::clamp(tapX - (tapX - blockX) * ratio, viewWidth - kTapZoomMargin - width, kTapZoomMargin);
    // The fixed point p of x -> p + ratio * (x - p) that takes blockX to left.
    return (left - ratio * blockX) / (1 - ratio);
}

// A double tap's zoom easing in over the same 15 frames as a button's, in powers of 2, about a
// fixed point.
struct TapZoomEase {
    double from { 0 };
    double to { 0 };
    double start { 0 };
    double anchorX { 0 };
    double anchorY { 0 };
    // The last double tap's zoom in, for the next to undo.
    double zoomedTo { 0 };
    double zoomedFrom { 0 };

    bool running() const { return start > 0; }
    // The zoom at now, and running() false once it's there.
    double step(double now, double frames)
    {
        double done = std::min(1.0, (now - start) * 60 / 1000 / frames);
        if (done >= 1)
            start = 0;
        return from * std::pow(to / from, done);
    }
};

} // namespace BiscottiWeb
