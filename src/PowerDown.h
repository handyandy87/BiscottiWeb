// Keeping the console up through a video, and when its power-down notice shows. Plain numbers, so
// the Mac checks the timing; Browser.cpp makes the system calls.

#pragma once

#include <algorithm>
#include <cstdint>

namespace BiscottiWeb {

// IMStartAPDVideoMode is asked for as a video starts to play and again every few seconds while it
// does, so the console doesn't power down mid-video.
class ApdVideoKeeper {
public:
    enum class Step {
        None,
        Start,
        Again,
        Stop,
    };

    explicit ApdVideoKeeper(double everyMs = 10000)
        : m_every(everyMs)
    {
    }

    // A video in the full-screen player or any media playing in the page keeps the console up.
    static bool holds(bool playerVideo, bool inPageMedia) { return playerVideo || inPageMedia; }

    Step step(bool playing, double now)
    {
        if (!playing) {
            bool was = m_on;
            m_on = false;
            return was ? Step::Stop : Step::None;
        }
        if (!m_on) {
            m_on = true;
            m_last = now;
            return Step::Start;
        }
        if (now - m_last >= m_every) {
            m_last = now;
            return Step::Again;
        }
        return Step::None;
    }

private:
    double m_every;
    double m_last { 0 };
    bool m_on { false };
};

// The notice fades in when the console is within warnSeconds of powering down and out when it isn't,
// in the APD layout's In and Out frames of the browser's 60 a second.
class ApdNoticeTimer {
public:
    explicit ApdNoticeTimer(double fadeFrames = 20, uint32_t warnSeconds = 60)
        : m_fade(fadeFrames)
        , m_warn(warnSeconds)
    {
    }

    // secondsLeft is what the console says is left before it powers down, enabled whether it will.
    // Returns true when the notice came up or went away just now.
    bool update(bool enabled, uint32_t secondsLeft, double now)
    {
        bool want = enabled && secondsLeft > 0 && secondsLeft <= m_warn;
        if (want == m_up)
            return false;
        m_up = want;
        m_since = now;
        m_everUp = true;
        return true;
    }

    bool wanted() const { return m_up; }
    // Still drawn: up, or fading out.
    bool visible(double now) const { return m_up || (m_everUp && frame(now) < m_fade); }
    bool animating(double now) const { return m_everUp && frame(now) < m_fade; }
    // How far In or Out is, in frames, clamped to the fade's length.
    double frame(double now) const { return std::clamp((now - m_since) * 60 / 1000, 0.0, m_fade); }
    bool fadingOut(double now) const { return !m_up && visible(now); }

private:
    double m_fade;
    uint32_t m_warn;
    double m_since { 0 };
    bool m_up { false };
    bool m_everUp { false };
};

} // namespace BiscottiWeb
