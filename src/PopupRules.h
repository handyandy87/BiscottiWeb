// What a page's request for a new window gets, and when the start page may reload under the user.
// Apart from the session so the Mac can test it.
#pragma once

namespace BiscottiWeb {

enum class WindowVerdict {
    // The window opens and shows.
    Open,
    // A timer or a load asked, with no tap, click or key behind it.
    NoGesture,
    // The page asking isn't the tab showing.
    AskerHidden,
    // Every tab is in use. The asker stays where it is.
    TooMany,
};

// gesture is whether a tap, click or key is behind the request, askerVisible whether the asking page
// is the tab showing, tabs the open count and limit the most there can be.
inline WindowVerdict windowVerdict(bool gesture, bool askerVisible, int tabs, int limit)
{
    if (!askerVisible)
        return WindowVerdict::AskerHidden;
    if (!gesture)
        return WindowVerdict::NoGesture;
    if (tabs >= limit)
        return WindowVerdict::TooMany;
    return WindowVerdict::Open;
}

inline const char* windowVerdictName(WindowVerdict verdict)
{
    switch (verdict) {
    case WindowVerdict::Open:
        return "opens";
    case WindowVerdict::NoGesture:
        return "no tap or key behind it, turned down";
    case WindowVerdict::AskerHidden:
        return "asked from a tab that isn't showing, turned down";
    case WindowVerdict::TooMany:
        return "every tab is in use, turned down";
    }
    return "";
}

// Only a turned-down request the user asked for says so.
inline bool windowNotice(WindowVerdict verdict)
{
    return verdict == WindowVerdict::TooMany;
}

// The start page reloads for its new icons once the last one is in, but not under a finger, a menu,
// a list, the keyboard or a touch that ended less than quietMs ago. lastTouchMs is negative when
// there hasn't been one.
inline bool startReloadReady(double nowMs, double lastTouchMs, bool touching, bool somethingUp, double quietMs = 2000)
{
    if (touching || somethingUp)
        return false;
    return lastTouchMs < 0 || nowMs - lastTouchMs >= quietMs;
}

} // namespace BiscottiWeb
