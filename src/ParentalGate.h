// What the console's Parental Controls do to the browser as a whole when it starts: nothing, ask for
// the PIN before any page loads, or turn it away. Kept apart from the session so the Mac can test it.
#pragma once

namespace BiscottiWeb {

enum class LaunchGate {
    // Not restricted, or the check is off.
    Open,
    // Restricted with a PIN to lift it: ask, and open on the right one.
    AskPin,
    // Restricted and no PIN to lift it with: say so and close.
    Blocked,
};

// enabled is BISCOTTI_WEB_PARENTAL, restricted the account's p_acct.int_browser, pinRead whether the PIN
// came out of the system config.
inline LaunchGate launchGate(bool enabled, bool restricted, bool pinRead)
{
    if (!enabled || !restricted)
        return LaunchGate::Open;
    return pinRead ? LaunchGate::AskPin : LaunchGate::Blocked;
}

// Three tries at the PIN, as the console browser gives.
class PinTries {
public:
    static constexpr int kTries = 3;

    enum class Result { Accepted, Again, Locked };

    void start() { m_left = kTries; m_armed = true; }
    // Starts once. Asking again after a wrong PIN or a cancel leaves the count where it is, so
    // the tries don't come back until the app restarts.
    void arm()
    {
        if (!m_armed)
            start();
    }
    int left() const { return m_left; }

    // One entry. A right PIN is accepted whatever is left. A wrong one is Again until the last try,
    // then Locked, and nothing is accepted after that until start().
    Result attempt(bool right)
    {
        if (m_left <= 0)
            return Result::Locked;
        if (right)
            return Result::Accepted;
        return --m_left > 0 ? Result::Again : Result::Locked;
    }

private:
    int m_left { 0 };
    bool m_armed { false };
};

} // namespace BiscottiWeb
