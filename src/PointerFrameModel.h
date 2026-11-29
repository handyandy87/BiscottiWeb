// The marks under a finger on the page: NodeFrameMouse's shade under a link and SelectFrameDrc's
// corner marks around a control. Where each one goes and when it plays, as plain numbers the Mac
// checks. Placement is FocusFrameModel.h's.

#pragma once

#include "FocusFrameModel.h"

#include <algorithm>

namespace BiscottiWeb {

// What a touch lands on, as the engine's pointedAt tells it.
enum class PointedKind { None, Link, Control };

// A touch on the page that starts on a link shades it and one that starts on a control marks it.
// Anything else shows nothing.
inline bool wantsShade(PointedKind kind) { return kind == PointedKind::Link; }
inline bool wantsSelectFrame(PointedKind kind) { return kind == PointedKind::Control; }

// Corner marks stand outside the control by this much on each side, in GamePad pixels.
constexpr double kSelectFramePad = 8;

// The corner marks' window for a control already placed on a screen: the control's size and the
// padding on each side, at the screen's scale.
inline double selectFrameSize(double elementSize, double screenScale)
{
    return elementSize + 2 * kSelectFramePad * screenScale;
}

enum class PointedPhase { In, Hold, Out };

// One mark under one touch. It plays In (none when inFrames is 0) the moment a touch lands on what
// it marks, holds while the finger stays, and plays Out when the finger lifts or the touch turns
// into a drag, and then is gone.
class PointedTimer {
public:
    PointedTimer(double inFrames, double outFrames)
        : m_inFrames(inFrames)
        , m_outFrames(outFrames)
    {
    }

    // Once a loop: whether a finger is down on a target and the target's box. A new touch starts
    // In at its box; the box stays where the touch began. True when In starts.
    bool update(bool have, const ViewRect& rect, double now)
    {
        if (m_shown && !have) {
            m_shown = false;
            m_start = now;
            return false;
        }
        if (!have || m_shown)
            return false;
        m_shown = true;
        m_start = now;
        m_rect = rect;
        return true;
    }

    struct Pose {
        bool drawn { false };
        PointedPhase phase { PointedPhase::In };
        // Frames into the phase, which Hold counts on from the end of In.
        double frame { 0 };
        ViewRect rect;
        bool operator==(const Pose&) const = default;
    };

    Pose pose(double now) const
    {
        Pose pose;
        double frame = (now - m_start) * 60 / 1000;
        if (m_start < 0 || frame < 0 || (!m_shown && frame >= m_outFrames))
            return pose;
        pose.drawn = true;
        pose.rect = m_rect;
        if (!m_shown) {
            pose.phase = PointedPhase::Out;
            pose.frame = frame;
        } else if (frame < m_inFrames) {
            pose.phase = PointedPhase::In;
            pose.frame = frame;
        } else {
            pose.phase = PointedPhase::Hold;
            pose.frame = frame - m_inFrames;
        }
        return pose;
    }

    bool shown() const { return m_shown; }

private:
    double m_inFrames;
    double m_outFrames;
    bool m_shown { false };
    double m_start { -1 };
    ViewRect m_rect;
};

} // namespace BiscottiWeb
