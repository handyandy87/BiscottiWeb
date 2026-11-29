// The console browser's D-pad frame, NodeFrameFocused, around the page's element with focus on the
// GamePad and the TV, placed and timed by FocusFrameModel.h.

#pragma once

#include "FocusFrameModel.h"
#include "Scene.h"

namespace BiscottiWeb {

class FocusFrame {
public:
    FocusFrame();

    // Once a loop, as FocusFrameTimer::update.
    bool update(bool have, const ViewRect& rect, bool pressed, bool touched, double now) { return m_timer.update(have, rect, pressed, touched, now); }
    FocusFrameTimer::Pose pose(double now) const { return m_timer.pose(now); }
    bool shown() const { return m_timer.shown(); }
    // Adds the frame's quads for the screen whose page box is box, the view being viewWidth by
    // viewHeight.
    void emit(std::vector<Quad>&, const Box& box, int viewWidth, int viewHeight, double now);

private:
    Scene m_scene;
    FocusFrameTimer m_timer;
};

} // namespace BiscottiWeb
