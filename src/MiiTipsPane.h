// The console browser's MiiTipsDrc: the speech balloon by the Mii next to the toolbar, sized for its
// lines, popping In, waiting, and going Out on time or on a tap.

#pragma once

#include "MiiTips.h"
#include "Scene.h"

namespace BiscottiWeb {

class MiiTipsPane {
public:
    MiiTipsPane();

    // Puts tip up at now.
    void show(const MiiTip&, double now);
    // A tap at x, y on the GamePad: true when it was on the balloon, which then goes.
    bool tap(int x, int y, double now);
    // Takes it down early, as when the toolbar goes. False when it wasn't up.
    bool dismiss(double now) { return m_timer.dismiss(now); }
    bool visible(double now) const { return m_timer.visible(now); }
    // In and Out draw every frame, Wait's slow bob less often.
    bool fading(double now) const;
    void emit(std::vector<Quad>&, float x, float y, double now);

    // How long a tip stays up after its In, in ms.
    static constexpr double kHoldMs = 6000;

private:
    Scene m_scene;
    TipBalloonTimer m_timer;
    int m_lines { 1 };
    float m_x { 0 };
    float m_y { 0 };
};

} // namespace BiscottiWeb
