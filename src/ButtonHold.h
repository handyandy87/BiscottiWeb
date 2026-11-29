// A button that does one thing when it's tapped and another when it's held: tapped, it acts as it
// lifts, and held for the hold time, it acts once at that moment and its lift does nothing more.
// Held B closes the tab, tapped B goes back.
#pragma once

namespace BiscottiWeb {

class ButtonHold {
public:
    // Half a second, like the other holds in the browser.
    static constexpr double kHoldMs = 500;

    explicit ButtonHold(double holdMs = kHoldMs)
        : m_holdMs(holdMs)
    {
    }

    enum class Lift { Nothing, Tap };

    void press(double now)
    {
        m_down = true;
        m_fired = false;
        m_at = now;
    }

    // True once, on the first call at or past the hold time with the button still down.
    bool fire(double now)
    {
        if (!m_down || m_fired || now - m_at < m_holdMs)
            return false;
        m_fired = true;
        return true;
    }

    // The button came up. Tap when it went up before the hold time and no press was lost.
    Lift release()
    {
        bool tap = m_down && !m_fired;
        m_down = false;
        m_fired = false;
        return tap ? Lift::Tap : Lift::Nothing;
    }

    // Forgets a press, for a button that was let go while something else had the input.
    void cancel()
    {
        m_down = false;
        m_fired = false;
    }

    bool down() const { return m_down; }
    double holdMs() const { return m_holdMs; }

private:
    double m_holdMs;
    bool m_down { false };
    bool m_fired { false };
    double m_at { 0 };
};

} // namespace BiscottiWeb
