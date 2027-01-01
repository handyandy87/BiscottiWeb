// When the HOME menu is refused, and the crossed-out house that says so. Plain numbers, so the Mac
// checks the timing; Browser.cpp makes the system call and draws the sign.

#pragma once

#include <algorithm>

namespace BiscottiWeb {

class HomeNixTimer {
public:
    // frames is how long the layout's HomeNixSign runs, in the browser's 60 a second.
    explicit HomeNixTimer(double frames = 78)
        : m_frames(frames)
    {
    }

    // The most of the loading screen that HOME is refused for, so a slow first page can't hold it.
    static constexpr double kLongest = 5000;
    // Whether a loading screen that has been up for shownMs refuses HOME.
    static bool loadingRefuses(bool visible, double shownMs) { return visible && shownMs < kLongest; }

    // The HOME menu is refused while loading. Returns true when that changed.
    bool refuse(bool loading)
    {
        if (loading == m_refusing)
            return false;
        m_refusing = loading;
        return true;
    }
    bool refusing() const { return m_refusing; }

    // HOME was pressed. It only counts while the menu is refused, and a press during the sign
    // starts it over. True when the sign started.
    bool pressed(double now)
    {
        if (!m_refusing)
            return false;
        m_start = now;
        m_shown = true;
        return true;
    }

    bool visible(double now) const { return m_shown && frame(now) < m_frames; }
    double frame(double now) const { return std::max(0.0, (now - m_start) * 60 / 1000); }

private:
    double m_frames;
    double m_start { 0 };
    bool m_shown { false };
    bool m_refusing { false };
};

} // namespace BiscottiWeb
