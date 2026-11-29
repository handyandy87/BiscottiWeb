// The console browser's APD layout on the TV: the dark window that says the console will power
// down shortly.

#pragma once

#include "PowerDown.h"
#include "Scene.h"

namespace BiscottiWeb {

class ApdNotice {
public:
    ApdNotice();

    // Whether the notice shows, from the seconds the console says are left. True when it just
    // came up or went away.
    bool update(bool enabled, uint32_t secondsLeft, double now) { return m_timer.update(enabled, secondsLeft, now); }
    bool visible(double now) const { return m_timer.visible(now); }
    bool animating(double now) const { return m_timer.animating(now); }
    void emit(std::vector<Quad>&, float x, float y, double now);

private:
    Scene m_scene;
    ApdNoticeTimer m_timer;
};

} // namespace BiscottiWeb
