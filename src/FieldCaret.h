// The glowing bar at the caret in a field Biscotti Web draws itself, TextSWKBDdecorCursor. It
// blinks from the moment the caret last moved, timed by FieldCaretModel.h.

#pragma once

#include "Scene.h"

#include <vector>

namespace BiscottiWeb {

class FieldCaret {
public:
    FieldCaret();

    // The caret moved or text changed at now, so it shows solid and blinks from there.
    void moved(double now) { m_movedAt = now; }
    // Adds the caret's quads with the bar's bottom left corner at x, y.
    void emit(std::vector<Quad>&, float x, float y, double now);
    // The bar's height, for placing it on a line of text.
    float height() const;

private:
    Scene m_scene;
    double m_movedAt { 0 };
};

} // namespace BiscottiWeb
