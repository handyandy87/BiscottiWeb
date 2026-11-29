// The sampling profiler's settings from profile.txt, and when a page load starts a new profile.
// With profile.txt in the data folder, every load a tab starts begins profile-N.bin unless the one
// running began under kProfileFoldMs ago, which folds a redirect or a bookmark's own load into it.
// Lines are name=value: interval, microseconds between samples, 100 at least; seconds, how long a
// page is followed, 60 at most; megabytes, room for the samples, 1 at least.

#pragma once

#include <cstdio>
#include <cstring>

namespace BiscottiWeb {

constexpr double kProfileFoldMs = 5000;

struct PageProfileSettings {
    unsigned interval { 1000 };
    unsigned seconds { 40 };
    unsigned megabytes { 32 };

    // One line of profile.txt. Lines that aren't name=value with a known name change nothing.
    void read(const char* line)
    {
        char name[32];
        unsigned value;
        if (sscanf(line, " %31[a-z] = %u", name, &value) != 2)
            return;
        if (!strcmp(name, "interval"))
            interval = value < 100 ? 100 : value;
        else if (!strcmp(name, "seconds"))
            seconds = value > 60 ? 60 : value;
        else if (!strcmp(name, "megabytes"))
            megabytes = value < 1 ? 1 : value;
    }
};

// Whether a load starting at now begins a new profile: none is running, or the one running began
// kProfileFoldMs or more ago.
inline bool loadStartsProfile(bool active, double startedAt, double now)
{
    return !active || now - startedAt >= kProfileFoldMs;
}

} // namespace BiscottiWeb
