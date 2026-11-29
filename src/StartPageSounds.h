// The sounds of a finger on the start page's favorites and its fold arrow. The page can't play
// them, so it logs what the finger does ("start page sound: down favorite", "off", "up on",
// "up off") and this turns each line into the sound to play: Down as it lands, Go on lifting on
// the same thing, Cancel as it slid off. Plain C++ so the Mac checks run it.

#pragma once

#include "UiSoundTriggers.h"

#include <string>

namespace BiscottiWeb {

using Present::PressEvent;
using Present::PressSounds;

enum class StartPageSound {
    None,
    Down,
    Cancel,
    FavoriteGo,
    ArrowGo,
};

class StartPageSounds {
public:
    static constexpr const char* kPrefix = "start page sound: ";

    static bool isSoundLine(const std::string& message)
    {
        return message.compare(0, std::char_traits<char>::length(kPrefix), kPrefix) == 0;
    }

    // One logged line. A line that isn't one of the page's gives None.
    StartPageSound handle(const std::string& message)
    {
        if (!isSoundLine(message))
            return StartPageSound::None;
        std::string what = message.substr(std::char_traits<char>::length(kPrefix));
        if (what == "down favorite" || what == "down arrow") {
            m_arrow = what == "down arrow";
            return m_press.down(true) == PressEvent::Down ? StartPageSound::Down : StartPageSound::None;
        }
        if (what == "off")
            return m_press.move(false) == PressEvent::Cancel ? StartPageSound::Cancel : StartPageSound::None;
        if (what == "up on" || what == "up off") {
            switch (m_press.up(what == "up on")) {
            case PressEvent::Go:
                return m_arrow ? StartPageSound::ArrowGo : StartPageSound::FavoriteGo;
            case PressEvent::Cancel:
                return StartPageSound::Cancel;
            default:
                return StartPageSound::None;
            }
        }
        return StartPageSound::None;
    }

private:
    PressSounds m_press;
    bool m_arrow { false };
};

} // namespace BiscottiWeb
