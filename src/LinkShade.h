// The shade under the link a finger is on, NodeFrameMouse, in the slot the D-pad's frame uses. It
// shows on both screens from the touch until the lift, then fades, placed and timed by
// PointerFrameModel.h.

#pragma once

#include "PointerFrameModel.h"
#include "Scene.h"

namespace BiscottiWeb {

class LinkShade {
public:
    LinkShade();

    // Once a loop, as PointedTimer::update.
    bool update(bool have, const ViewRect& rect, double now) { return m_timer.update(have, rect, now); }
    PointedTimer::Pose pose(double now) const { return m_timer.pose(now); }
    bool shown() const { return m_timer.shown(); }
    // Adds the shade's quads for the screen whose page box is box, the view being viewWidth by
    // viewHeight.
    void emit(std::vector<Quad>&, const Box& box, int viewWidth, int viewHeight, double now);

private:
    Scene m_scene;
    PointedTimer m_timer;
};

} // namespace BiscottiWeb
