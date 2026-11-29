// The console browser's touch ripples: TouchEffectMDrc and TouchEffectMTv, a ring that spins out and
// fades from where a tap on the page landed, and the smaller TouchEffectSDrc and TouchEffectSTv for a
// tap on the browser's own controls.

#pragma once

#include "RippleTimer.h"
#include "Scene.h"
#include "ScrollMath.h"

namespace BiscottiWeb {

class TouchRipple {
public:
    enum class Size { Page, Control };
    explicit TouchRipple(Size = Size::Page);

    // A tap landed at x, y on the GamePad, with the page's box there and on the TV.
    void tap(double x, double y, const Box& gamePad, const Box& tv, double now);
    // Whether any ripple is still playing at now.
    bool visible(double now) { return m_timer.active(now); }
    // Adds the quads of every ripple playing, posed for now.
    void emit(bool tv, std::vector<Quad>&, double now);

private:
    Scene m_pad;
    Scene m_tv;
    RippleTimer m_timer;
    int m_emit;
};

} // namespace BiscottiWeb
