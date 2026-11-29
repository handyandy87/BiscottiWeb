// Whether a page may zoom. The start page is a static landing page, so it stays at its fixed scale
// unless BISCOTTI_WEB_START_PAGE_ZOOM=1 turns zoom back on for it. Every other page zooms.
#pragma once

namespace BiscottiWeb {

class StartPageZoom {
public:
    // Ignored zoom inputs log at most this often.
    static constexpr double kLogGapMs = 2000;

    explicit StartPageZoom(bool allowed = false)
        : m_allowed(allowed)
    {
    }

    bool allowed() const { return m_allowed; }

    // True when a page on the start page, or not, can't zoom.
    bool locked(bool onStartPage) const { return onStartPage && !m_allowed; }

    // True when a log line is due for an ignored input at now.
    bool shouldLog(double now)
    {
        if (m_loggedAt > 0 && now - m_loggedAt < kLogGapMs)
            return false;
        m_loggedAt = now;
        return true;
    }

private:
    bool m_allowed;
    double m_loggedAt { 0 };
};

}
