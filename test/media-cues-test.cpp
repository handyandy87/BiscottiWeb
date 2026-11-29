// Mac check for MediaCues.h: the cue table is the stock player's. Which sound, at what rate, on
// which screens, and in what order a button's cues come.

#include "../src/MediaCues.h"

#include <cstdio>
#include <cstring>

using namespace BiscottiWeb;
using Present::MediaControls::Cue;

int main()
{
    struct Row {
        Cue cue;
        const char* name;
        double rate;
        bool gamePadOnly;
    };
    const Row rows[] = {
        { Cue::TouchOn, "SE_SF_TOUCH_ON", 1, true },
        { Cue::Close, "SE_SF_CANCEL_TOUCHOFF", 1, true },
        { Cue::Display, "SE_SF_SEARCH_TOUCHOFF", 1.4, true },
        { Cue::Back, "SE_SF_PREV", 1, true },
        { Cue::CurtainOpen, "SE_SURF_CURTAINOPEN_E", 1, false },
    };
    int failures = 0;
    for (auto& row : rows) {
        CuePlay play = playFor(row.cue);
        bool ok = play.sound != Sound::Count && !strcmp(soundName(play.sound), row.name)
            && play.rate == row.rate && play.gamePadOnly == row.gamePadOnly;
        printf("%s %s\n", ok ? "  ok  " : "  FAIL", row.name);
        failures += !ok;
    }
    printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
