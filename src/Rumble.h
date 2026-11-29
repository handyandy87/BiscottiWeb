// The GamePad's motor on a button press and on an error page: the patterns, and when one is let through.
// The console browser never rumbles, so this is Biscotti Web's own and off unless asked for.

#pragma once

#include <cstddef>
#include <cstdint>

namespace BiscottiWeb {

enum class RumbleKind {
    Press,
    Error,
};

struct RumblePattern {
    // One byte a step, 0xff for the motor on and 0 for off.
    uint8_t steps[4] { };
    uint8_t length { 0 };
};

// A press is one short tick, an error a double one.
inline RumblePattern rumblePattern(RumbleKind kind)
{
    if (kind == RumbleKind::Error)
        return { { 0xff, 0x00, 0xff, 0x00 }, 4 };
    return { { 0xff, 0x00, 0x00, 0x00 }, 1 };
}

class RumbleGate {
public:
    // Presses closer together than this are one.
    static constexpr double kGapMs = 150;

    // Whether to rumble for kind at nowMs. Never while a video plays, so the motor doesn't run under it,
    // and never twice inside kGapMs. A turned down gate lets nothing through.
    bool allow(bool enabled, RumbleKind kind, double nowMs, bool mediaActive)
    {
        if (!enabled || mediaActive)
            return false;
        // An error goes through a press that came just before it.
        if (m_any && nowMs - m_last < kGapMs && !(kind == RumbleKind::Error && m_lastKind == RumbleKind::Press))
            return false;
        m_any = true;
        m_last = nowMs;
        m_lastKind = kind;
        return true;
    }

private:
    bool m_any { false };
    double m_last { 0 };
    RumbleKind m_lastKind { RumbleKind::Press };
};

} // namespace BiscottiWeb
