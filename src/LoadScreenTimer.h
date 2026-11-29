// When the console browser's AppLoading screen is up, and when SE_BAR_WAITING plays. The screen
// covers the TV from when the browser comes up until the first page has loaded, then fades out in
// the layout's Out frames. The sound repeats while a load runs past a wait, one pass after another
// since the sound pack holds a sound once through. Plain numbers, so the Mac checks the timing.

#pragma once

#include <algorithm>
#include <cmath>

namespace BiscottiWeb {

class LoadScreenTimer {
public:
    enum class Phase {
        Idle,
        Showing,
        Leaving,
        Done,
    };

    // outFrames is how long Out runs, in the browser's 60 a second. The screen leaves by itself after
    // timeoutMs with no page loaded, so a page that never finishes can't keep it up.
    explicit LoadScreenTimer(double outFrames, double timeoutMs = 20000)
        : m_outFrames(outFrames)
        , m_timeout(timeoutMs)
    {
    }

    void start(double now)
    {
        if (m_phase == Phase::Idle) {
            m_phase = Phase::Showing;
            m_start = now;
        }
    }

    // The screen is up and the start has more to do: the time it may stay for a page counts from now.
    void rearm(double now)
    {
        if (m_phase == Phase::Showing)
            m_start = now;
    }

    // The first page finished loading, or failed to.
    void ready(double now)
    {
        if (m_phase == Phase::Showing)
            leave(now);
    }

    Phase phase(double now)
    {
        if (m_phase == Phase::Showing && now - m_start >= m_timeout)
            leave(now);
        if (m_phase == Phase::Leaving && outFrame(now) >= m_outFrames)
            m_phase = Phase::Done;
        return m_phase;
    }

    bool visible(double now)
    {
        auto now_ = phase(now);
        return now_ == Phase::Showing || now_ == Phase::Leaving;
    }

    // Whether the TV's empty progress bar, DummyProgBarTv, is over the screen: while it shows, and not
    // in the fade out, where it would darken the page coming up under it.
    static bool barShown(Phase phase) { return phase == Phase::Showing; }
    // How far the spinner's loop is at now, in frames, for a loop of loopFrames.
    double spinFrame(double now, double loopFrames) const { return std::fmod(std::max(0.0, now - m_start) * 60 / 1000, loopFrames); }
    // How far Out is, 0 before it starts.
    double outFrame(double now) const { return m_phase == Phase::Showing ? 0 : std::max(0.0, (now - m_leftAt) * 60 / 1000); }
    // How long the screen stayed up, for the log.
    double shownFor(double now) const { return (m_phase == Phase::Showing ? now : m_leftAt) - m_start; }

private:
    void leave(double now)
    {
        m_phase = Phase::Leaving;
        m_leftAt = now;
    }

    double m_outFrames;
    double m_timeout;
    Phase m_phase { Phase::Idle };
    double m_start { 0 };
    double m_leftAt { 0 };
};

class WaitingLoop {
public:
    // A load that's gone on for afterMs plays the sound.
    explicit WaitingLoop(double afterMs = 2000)
        : m_after(afterMs)
    {
    }

    // Whether to start the sound now: loading, past the wait, and the last pass over. periodMs is
    // the sound's length. A load that ends starts the count again for the next.
    bool step(bool loading, double now, double periodMs)
    {
        if (!loading) {
            m_since = -1;
            m_last = -1;
            return false;
        }
        if (m_since < 0)
            m_since = now;
        if (now - m_since < m_after || periodMs <= 0)
            return false;
        if (m_last >= 0 && now - m_last < periodMs)
            return false;
        m_last = now;
        return true;
    }

    bool playing() const { return m_last >= 0; }

private:
    double m_after;
    double m_since { -1 };
    double m_last { -1 };
};

} // namespace BiscottiWeb
