// The console browser's tilt scrolling marks: LoupeFrame, a glowing frame around the TV, LoupeRailDrc
// and LoupeRailTv down both screens' sides, and Loupe, the tilting GamePad picture on the TV for the
// first seconds of a turn of tilt scrolling, posed by how far the pad is tipped.

#pragma once

#include "Scene.h"
#include "TiltScroll.h"

namespace BiscottiWeb {

class LoupePane {
public:
    LoupePane();

    // Tilt scrolling on or off at now, called every loop so the hint can time out. True when what
    // shows changed.
    bool update(bool on, double now);
    // How far past the rest the pad is, in degrees, below the rest negative.
    void setTilt(double degrees) { m_degrees = degrees; }
    bool visible(double now) const { return m_marks.visible(now); }
    bool on() const { return m_marks.wanted(); }
    // Whether a fade is running, the marks' or the hint's, which draws every frame. The frame's
    // pulse alone can draw less often.
    bool fading(double now) const { return m_marks.animating(now) || m_hintFade.animating(now); }
    void emitTv(std::vector<Quad>&, float x, float y, double now);
    void emitGamePad(std::vector<Quad>&, float x, float y, double now);

    // How long the GamePad picture stays after tilting starts, in ms.
    static constexpr double kHintMs = 3000;

private:
    Scene m_frame;
    Scene m_railTv;
    Scene m_railPad;
    Scene m_hint;
    TiltFade m_marks;
    TiltFade m_hintFade { 10 };
    double m_since { 0 };
    double m_degrees { 0 };
};

} // namespace BiscottiWeb
