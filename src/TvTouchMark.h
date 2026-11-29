// The console browser's TouchMark on the TV: a blue dot where the finger is on the GamePad while a
// drag scrolls the page, pulsing with Wait while it's held and shrinking away with Emit when it
// lifts. The TV mirrors the page, so the dot goes at the same place in the page there.

#pragma once

#include "Scene.h"
#include "ScrollMath.h"

namespace BiscottiWeb {

class TvTouchMark {
public:
    TvTouchMark();

    // A drag on the page is at x, y on the GamePad, with its page box there and on the TV.
    void hold(double x, double y, const Box& gamePad, const Box& tv, double now);
    // The finger lifted: Emit plays where it was.
    void lift(double now);
    // Whether the dot shows at now, held or still shrinking.
    bool visible(double now) const;
    // Adds the dot's quads for the TV, posed for now.
    void emit(std::vector<Quad>&, double now);

private:
    Scene m_scene;
    double m_x { 0 };
    double m_y { 0 };
    bool m_held { false };
    double m_since { -1 };
    double m_liftedAt { -1 };
};

} // namespace BiscottiWeb
