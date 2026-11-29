// The TV's curtain: the console browser's Curtain layout drawn over everything on the TV while it's
// closed or on the move, and CurtainReminder on the GamePad saying the TV's curtain is closed.
// Closing slides the drapes in, drops the valance and lets the drapes sway; opening runs the slide
// back and lifts the valance at 1.8 times. Each starts from where the other left off. Fully open,
// neither draws. The flourish of a held X goes over it: SpotLight's two lights and Effect's stars,
// timed by CurtainShowModel.h.

#pragma once

#include "CurtainShowModel.h"
#include "Scene.h"

#include <vector>

namespace BiscottiWeb {

class TvCurtain {
public:
    TvCurtain();

    // Starts closing or opening at now. Asking for what it already is does nothing. atRest closes with
    // the drapes already settled and no reminder on the GamePad.
    void set(bool closed, double now, bool atRest = false);
    bool closed() const { return m_closed; }
    // Poses both layouts for now.
    void pose(double now);
    // Whether the last pose moved anything, so another is due. The drapes sway for as long as
    // they're closed.
    bool animating() const { return m_showing; }
    // Poses the flourish at frame, 1/60 s from its start, or puts it away for a negative one. release
    // is the frame X came up on, negative while it's down.
    void poseShow(double frame, double release = -1);
    bool showing() const { return m_show; }
    // Adds the drapes' quads with the layout's root at x, y on the TV, and the reminder's on the
    // GamePad.
    void emitTv(std::vector<Quad>&, float x, float y);
    void emitGamePad(std::vector<Quad>&);
    // The lights and then the stars over the drapes, centered like the drapes' layout.
    void emitShow(std::vector<Quad>&, float x, float y);

private:
    Scene m_drapes;
    Scene m_reminder;
    Scene m_lights;
    Scene m_stars;
    CurtainShowModel m_model;
    bool m_show { false };
    bool m_throwing { false };
    bool m_closed { false };
    // Closed at the start: the reminder stays away until the curtain next changes.
    bool m_quiet { false };
    double m_since { 0 };
    bool m_showing { false };
    // Move_In's and TopCurtain_In's frames when the last change started.
    float m_moveFrom { 0 };
    float m_topFrom { 0 };
};

} // namespace BiscottiWeb
