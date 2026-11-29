// Which page the "page too big" question is about, whether the engine stopped its script, and what
// the log and the question say for each. Plain C++ so the Mac can test it.

#pragma once

#include "OwnText.h"

#include "Messages.h"

#include <string>
#include <vector>

namespace BiscottiWeb {

struct PageStop {
    int page { 0 };
    bool stoppedScript { false };
};

// The engine calls the same handler for a guard stop and for a hard release that left memory over its
// line, and only the first names a page through View::stoppedScript.
struct MemoryAsk {
    int page { 0 };
    bool stoppedScript { false };
};

// The page whose script the engine stopped, else the one in front with no stop.
inline MemoryAsk memoryAsk(const std::vector<PageStop>& pages, int current)
{
    for (const auto& entry : pages) {
        if (entry.stoppedScript)
            return { entry.page, true };
    }
    return { current, false };
}

inline const char* memoryAskLog(const MemoryAsk& ask, bool again)
{
    if (ask.stoppedScript)
        return again ? "out of memory again, the page's script was stopped, asked once since its load started"
                     : "out of memory, the page's script was stopped";
    return again ? "memory still over the hard line after a release, no script was stopped, asked once since its load started"
                 : "memory still over the hard line after a release, no script was stopped";
}

// The stock browser's text when a script was stopped. A YouTube watch page is offered its video on a
// lighter page in place of a reload.
inline std::string memoryAskText(const MemoryAsk& ask, bool watchPage)
{
    if (ask.stoppedScript && !watchPage)
        return stockText("Dialog_Reboot");
    return watchPage ? ownText("Own_Memory_OpenVideo")
                     : ownText("Own_Memory_Reload");
}

inline std::vector<std::string> memoryAskButtons(bool watchPage)
{
    return { stockText("Dialog_CancelBtn"), watchPage ? ownText("Own_Memory_VideoOnlyBtn") : stockText("Dialog_RebootBtn") };
}

} // namespace BiscottiWeb
