// The corner marks around the control a finger is on, SelectFrameDrc, on the GamePad only. They pop
// in, shimmer while the finger stays and grow away on the lift, placed and timed by
// PointerFrameModel.h.

#pragma once

#include "PointerFrameModel.h"
#include "Scene.h"

namespace BiscottiWeb {

class SelectFrame {
public:
    SelectFrame();
    // Whether the frame's corners read their turning shimmer map over the screen, as Wait animates it.
    void setShimmer(bool on) { m_scene.setPatternMaps(on); }

    // Once a loop, as PointedTimer::update.
    bool update(bool have, const ViewRect& rect, double now) { return m_timer.update(have, rect, now); }
    PointedTimer::Pose pose(double now) const { return m_timer.pose(now); }
    bool shown() const { return m_timer.shown(); }
    // Adds the marks' quads for the GamePad, whose page box is box, the view being viewWidth by
    // viewHeight.
    void emit(std::vector<Quad>&, const Box& box, int viewWidth, int viewHeight, double now);

private:
    Scene m_scene;
    PointedTimer m_timer;
};

} // namespace BiscottiWeb
