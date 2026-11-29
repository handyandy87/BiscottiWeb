// AppliTitle: the balloon beside the toolbar's search button that suggests searching for the
// suspended software's name through ToolBar_Balloon_SearchGameTitle. The text, width and duration
// are worked out here, so the Mac checks them and Shell draws what it is handed.

#pragma once

#include "Messages.h"

#include <algorithm>
#include <string>

namespace BiscottiWeb {

// B_Balloon, the bounds the text sits in, and the right edge the balloon keeps to, in GamePad pixels.
constexpr double kBalloonLeft = 409.081;
constexpr double kBalloonTop = 389.75;
constexpr double kBalloonMaxWidth = 419.169;
constexpr double kBalloonHeight = 43.5;
constexpr double kBalloonRight = kBalloonLeft + kBalloonMaxWidth;
// The text starts 25.7 inside the bounds and has 28 either side, T_Contents at 20 px.
constexpr double kBalloonPad = 28;
constexpr double kBalloonMinWidth = 140;
// How long it stays up after the app opens, in milliseconds. A tap on search takes it down sooner.
constexpr double kBalloonShownMs = 9000;
// The longest name it takes, in bytes. A longer one is cut at a UTF-8 boundary.
constexpr size_t kBalloonNameMax = 128;

// The suspended software's name with control characters and line breaks turned to spaces, runs of
// spaces made one and the ends trimmed, cut to kBalloonNameMax bytes without splitting a character.
inline std::string balloonName(const std::string& raw)
{
    std::string name;
    for (char character : raw) {
        unsigned char byte = static_cast<unsigned char>(character);
        bool space = byte < 0x20 || byte == 0x7f || byte == ' ';
        if (space) {
            if (!name.empty() && name.back() != ' ')
                name += ' ';
        } else
            name += character;
    }
    while (!name.empty() && name.back() == ' ')
        name.pop_back();
    if (name.size() > kBalloonNameMax) {
        size_t cut = kBalloonNameMax;
        while (cut > 0 && (static_cast<unsigned char>(name[cut]) & 0xc0) == 0x80)
            --cut;
        name.resize(cut);
        while (!name.empty() && name.back() == ' ')
            name.pop_back();
    }
    return name;
}

// ToolBar_Balloon_SearchGameTitle with the name in it, or nothing for no name.
inline std::string balloonText(const std::string& raw)
{
    std::string name = balloonName(raw);
    return name.empty() ? std::string() : stockText("ToolBar_Balloon_SearchGameTitle", { name });
}

// The balloon's width for a line of text that measures textWidth: the text and its padding, no
// narrower than the short pose and no wider than the layout's.
inline double balloonWidth(double textWidth)
{
    return std::clamp(textWidth + 2 * kBalloonPad, kBalloonMinWidth, kBalloonMaxWidth);
}

// Whether it's still up at now when it came up at since.
inline bool balloonUp(double now, double since)
{
    return since >= 0 && now >= since && now - since < kBalloonShownMs;
}

} // namespace BiscottiWeb
