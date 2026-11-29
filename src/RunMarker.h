// The running marker: a file in the data folder written at start and removed at a clean exit. One
// still there at the next start means the last run ended without closing, so that start keeps the
// saved tabs unloaded and opens the start page. The file holds nothing; its name is all that counts.
#pragma once

#include <string>

namespace BiscottiWeb {

inline const char* runMarkerName() { return "running"; }

// exists(path) says whether the file is there and write(path) puts it. True when the last run did
// not exit cleanly.
template<typename Exists, typename Write>
bool beginRun(const std::string& folder, Exists exists, Write write)
{
    std::string path = folder + "/" + runMarkerName();
    bool unclean = exists(path);
    write(path);
    return unclean;
}

// A clean exit takes the marker away. A fatal one the app caught leaves it, so the next start
// counts the run as unclean. True when the marker went.
template<typename Remove>
bool endRun(const std::string& folder, bool clean, Remove remove)
{
    if (clean)
        remove(folder + "/" + runMarkerName());
    return clean;
}

// Which saved tab loads at start and which wait. After an unclean exit none of the saved pages
// loads, the one that was showing included, and that tab opens on the start page.
struct RestorePlan {
    bool loadCurrent { true };
    bool currentOnStartPage { false };
};

inline RestorePlan planRestore(bool unclean)
{
    return unclean ? RestorePlan { false, true } : RestorePlan { true, false };
}

} // namespace BiscottiWeb
