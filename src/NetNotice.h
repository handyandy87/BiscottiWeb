// The notice for a load that failed because the console has no connection.

#pragma once

namespace BiscottiWeb {

// A load that couldn't resolve or reach its host (112-1006, 112-1007) on a console that isn't
// connected. The notice shows once until the console has been seen connected again.
inline bool noNetworkNotice(int errorCode, bool connected, bool& shown)
{
    if (connected) {
        shown = false;
        return false;
    }
    if (shown || (errorCode != 1006 && errorCode != 1007))
        return false;
    shown = true;
    return true;
}

} // namespace BiscottiWeb
