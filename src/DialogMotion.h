// A dialog coming up and going: DialogBase's In, OutYes and OutNo on the panel and what's on it,
// and MaskBlack's In and Out on the dim behind it, at the frames the layouts give. The dialog is
// drawn once into two layers, the panel and its contents, and each draw puts them together over
// the dim, scaled about the GamePad's middle and tilted by the panes' rot_x tracks, which the straight-on
// screen shows as the layer's height times the cosine of the turn.

#pragma once

#include "Scene.h"

#include <cairo.h>

namespace BiscottiWeb {

class DialogMotion {
public:
    enum class Kind { In, OutYes, OutNo };

    DialogMotion(int width, int height);
    ~DialogMotion();

    DialogMotion(const DialogMotion&) = delete;
    DialogMotion& operator=(const DialogMotion&) = delete;

    // Off, a dialog is up at once and gone at once.
    void setOn(bool on) { m_on = on; }

    // Each clears its layer and hands back something to draw a new dialog on, in the screen's
    // pixels, for the caller to destroy.
    cairo_t* panel();
    cairo_t* contents();

    void start(Kind, double now);
    // Whether the last composite() was short of the last frame, so another draw is due.
    bool moving() const { return m_frame < m_frames; }
    // Whether there's a dialog to draw: up, or on its way out.
    bool showing() const;
    // Whether it's still coming up at now. The console browser takes no input from a dialog then.
    bool opening(double now) const;
    // Draws the dim and the two layers as they are at now.
    void composite(cairo_t*, double now);

private:
    void paintLayer(cairo_t*, cairo_surface_t*, double scale, double tiltDegrees, double alpha);

    int m_width;
    int m_height;
    bool m_on { true };
    cairo_surface_t* m_panel;
    cairo_surface_t* m_contents;
    Scene m_base;
    Scene m_mask;
    Kind m_kind { Kind::OutNo };
    double m_start { 0 };
    // How long what started runs, and the frame the last composite() drew.
    float m_frames { 0 };
    float m_frame { 0 };
};

} // namespace BiscottiWeb
