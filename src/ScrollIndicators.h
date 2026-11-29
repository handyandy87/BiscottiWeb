// The page's scroll indicators, the console browser's ScrollIndicatorDrc on the GamePad and
// ScrollIndicatorTv on the TV: a gray bar inside the page's right edge for up and down and one
// inside its bottom edge for across, each only while the page is longer than the view that way.
// Their thickness and shortest length are the layouts' own window sizes, a bar lying down, and
// the vertical one is that bar turned on its side. They fade In while the
// page scrolls or a touch lands near those edges, stay kHold after the last of it and fade Out. A
// bar goes orange with Limit while a scroll pushes against its end, and back with Release. Neither
// layout has a touch area, so nothing takes a drag on them.

#pragma once

#include "Scene.h"
#include "ScrollMath.h"

#include <vector>

namespace BiscottiWeb {

class ScrollIndicators {
public:
    // How long they stay after the last scroll, in milliseconds. The layouts don't say, so it's a
    // pick of mine.
    static constexpr double kHold = 1000;

    ScrollIndicators();

    // The page's scroll as of now, on each axis, and how far the app asked it to scroll since the
    // last update, in view pixels. A move of the page wakes them. Returns whether the look changed.
    bool update(const ScrollAxis& x, const ScrollAxis& y, int askedX, int askedY, double now);
    // Wakes them with nothing scrolled, for a touch near the edges.
    void wake(double now);
    // Forgets the last scroll, so the next update doesn't count a change of page or tab as a move.
    void restart();
    bool visible() const { return m_fade.visible(); }
    // Adds the bars' quads for a screen whose page shows at page, in its pixels.
    void emit(bool tv, const Box& page, std::vector<Quad>&);
    // How thick the GamePad's bars are, for how near the edge a touch wakes them.
    int gamePadThickness() const { return static_cast<int>(m_gamePad.thickness); }

private:
    // The Limit and Release poses of one axis's bars.
    struct Edge {
        bool pushing { false };
        double since { -1 };
    };
    // One screen's layout, a scene for each bar, and the window's size as the layout has it.
    struct ScreenScenes {
        ScreenScenes(const browser_ui::Layout&, int pane, int animIn, int animOut, int animLimit, int animRelease);
        Scene vertical;
        Scene horizontal;
        int pane;
        int animIn;
        int animOut;
        int animLimit;
        int animRelease;
        float thickness;
        float minimum;
    };
    void pose(const ScreenScenes&, Scene&, const Edge&);

    ScreenScenes m_gamePad;
    ScreenScenes m_tv;
    IndicatorFade m_fade;
    ScrollAxis m_x;
    ScrollAxis m_y;
    bool m_have { false };
    Edge m_edgeX;
    Edge m_edgeY;
    double m_now { 0 };
};

} // namespace BiscottiWeb
