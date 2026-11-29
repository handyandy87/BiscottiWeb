// A tap on a start page favorite, told from the address changes the page reports. The page's link
// replaces its own entry with start#favorite-<slot>, so the history stays start, page and Back from
// the page goes to the start page.
#pragma once

#include <cstdlib>
#include <string>

namespace BiscottiWeb {

// The address the manual loads under in the log and the tab's own list until the page says otherwise.
inline constexpr const char* kManualURL = "biscottiweb:manual";

// The slot a favorite's address names, or -1.
inline int startFavoriteSlot(const std::string& url)
{
    size_t at = url.find("#favorite-");
    if (at == std::string::npos)
        return -1;
    const char* digits = url.c_str() + at + 10;
    return *digits >= '0' && *digits <= '9' ? atoi(digits) : -1;
}

// url is the address the page changed to. A favorite opens when it changes from the start page
// with no fragment to the start page with one. Coming back to an entry that carries the fragment
// doesn't, since the page it left isn't the start page.
inline int startFavoriteTap(const std::string& url, bool urlIsStart, const std::string& was, bool wasIsStart)
{
    if (!urlIsStart || !wasIsStart || was.find("#favorite-") != std::string::npos)
        return -1;
    return startFavoriteSlot(url);
}

// The Manual button does the same with start#manual, and the manual opens over that entry.
inline bool startManualTap(const std::string& url, bool urlIsStart, const std::string& was, bool wasIsStart)
{
    const std::string fragment = "#manual";
    if (!urlIsStart || !wasIsStart || was.find('#') != std::string::npos || url.size() <= fragment.size())
        return false;
    return !url.compare(url.size() - fragment.size(), std::string::npos, fragment);
}

} // namespace BiscottiWeb
