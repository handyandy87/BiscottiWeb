// The UI sound for each cue the full-screen player makes, the stock player's own: every one on the
// GamePad alone but X's curtain. The TV button's wave plays at 1.4 times its rate and is muted in
// the archive, so it makes no sound; B's SE_SF_PREV is packed already at its 1.25.

#pragma once

#include "MediaControls.h"
#include "UiSounds.h"

namespace BiscottiWeb {

struct CuePlay {
    Sound sound;
    double rate;
    bool gamePadOnly;
};

inline CuePlay playFor(Present::MediaControls::Cue cue)
{
    switch (cue) {
    case Present::MediaControls::Cue::TouchOn:
        return { Sound::PlayerTouchOn, 1, true };
    case Present::MediaControls::Cue::Close:
        return { Sound::Quit, 1, true };
    case Present::MediaControls::Cue::Display:
        return { Sound::SearchTouchOff, 1.4, true };
    case Present::MediaControls::Cue::Back:
        return { Sound::PreviousTab, 1, true };
    case Present::MediaControls::Cue::CurtainOpen:
        return { Sound::CurtainOpenE, 1, false };
    }
    return { Sound::Count, 1, true };
}

} // namespace BiscottiWeb
