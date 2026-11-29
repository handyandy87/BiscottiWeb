// What the X on a tab does, kept apart from the session so the Mac can test it.
#pragma once

namespace BiscottiWeb {

enum class TabClose {
    // No X, and closing does nothing.
    None,
    // The tab goes, and a neighbor shows.
    Close,
    // The only tab stays and goes back to the start page.
    StartPage,
    // The only tab already shows the start page. The X shows, and a tap on it puts the strip away.
    Stays,
};

// count is the open tabs, loneTabX whether the only one has an X, atStartPage whether the one
// being closed already shows the start page.
inline TabClose tabClose(int count, bool loneTabX, bool atStartPage)
{
    if (count > 1)
        return TabClose::Close;
    if (count == 1 && loneTabX)
        return atStartPage ? TabClose::Stays : TabClose::StartPage;
    return TabClose::None;
}

} // namespace BiscottiWeb
