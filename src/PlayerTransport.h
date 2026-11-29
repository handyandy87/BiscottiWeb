// The full-screen player's transport row on the GamePad: previous, back 10 s, on 10 s and next,
// over the bar's left end the way CC sits over its right, in the GamePad's 854x480 pixels. This
// says which buttons show, where, what each asks for, and where a Wii Remote pointing at the TV is
// in the same pixels. It draws nothing.

#pragma once

#include "BiscottiBrowsing.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace BiscottiWeb {
namespace PlayerTransport {

enum class Button {
    Previous,
    Back,
    Forward,
    Next,
};
constexpr int kButtons = 4;

inline const char* name(Button button)
{
    switch (button) {
    case Button::Previous: return "previous";
    case Button::Back: return "back 10 s";
    case Button::Forward: return "on 10 s";
    case Button::Next: return "next";
    }
    return "?";
}

// What the skip buttons move, in seconds.
constexpr double kSkip = 10;
// Each button's box: the CC button's size, a gap of 4 between them, from x 4. The row sits above
// the bar along the bottom and under it at the top, as CC does.
constexpr double kWidth = 72;
constexpr double kHeight = 40;
constexpr double kLeft = 4;
constexpr double kGap = 4;
constexpr double kBottomY = 384;
constexpr double kTopY = 56;
// The GamePad's pixels, which the bar's layout is in.
constexpr double kScreenWidth = 854;
constexpr double kScreenHeight = 480;

struct Box {
    double x { 0 };
    double y { 0 };
    double width { 0 };
    double height { 0 };

    bool contains(double px, double py) const { return px >= x && px < x + width && py >= y && py < y + height; }
};

inline Box box(Button button, bool top)
{
    int index = static_cast<int>(button);
    return { kLeft + index * (kWidth + kGap), top ? kTopY : kBottomY, kWidth, kHeight };
}

// Media that seeks: on-demand with a known length. Live and a length not known yet have no skip.
inline bool seeks(const Biscotti::MediaElement& element)
{
    return std::isfinite(element.duration) && element.duration > 0;
}

// The elements in the page's list with element, in the order they were made, which the ids keep.
// Empty when it isn't in one.
inline std::vector<uint64_t> playlist(const std::vector<Biscotti::MediaElement>& elements, const Biscotti::MediaElement& element)
{
    std::vector<uint64_t> out;
    if (element.playlist.empty())
        return out;
    for (auto& each : elements) {
        if (each.video && each.playlist == element.playlist)
            out.push_back(each.id);
    }
    std::sort(out.begin(), out.end());
    return out;
}

// The element step places along element's list, 0 for none: past either end, or no list.
inline uint64_t neighbor(const std::vector<Biscotti::MediaElement>& elements, const Biscotti::MediaElement& element, int step)
{
    auto list = playlist(elements, element);
    auto at = std::find(list.begin(), list.end(), element.id);
    if (at == list.end())
        return 0;
    long index = static_cast<long>(at - list.begin()) + step;
    return index >= 0 && index < static_cast<long>(list.size()) ? list[index] : 0;
}

// Which of the row shows: the skips for media that seeks, previous and next for a page with a
// media session handler for them or a list with one that way.
struct Shown {
    bool button[kButtons] { };

    bool any() const { return button[0] || button[1] || button[2] || button[3]; }
    bool operator==(const Shown&) const = default;
};

inline Shown shown(const Biscotti::MediaElement& element, const std::vector<Biscotti::MediaElement>& elements)
{
    Shown out;
    out.button[static_cast<int>(Button::Back)] = seeks(element);
    out.button[static_cast<int>(Button::Forward)] = seeks(element);
    out.button[static_cast<int>(Button::Previous)] = element.sessionPrevious || neighbor(elements, element, -1);
    out.button[static_cast<int>(Button::Next)] = element.sessionNext || neighbor(elements, element, 1);
    return out;
}

// ZL steps to the previous video of a marked playlist and ZR to the next, when the row has them.
// The button a shoulder asks for, -1 when the row lacks it.
inline int shoulderButton(const Shown& shown, bool right)
{
    Button button = right ? Button::Next : Button::Previous;
    return shown.button[static_cast<int>(button)] ? static_cast<int>(button) : -1;
}

// The button showing at x, y, -1 for none.
inline int buttonAt(const Shown& shown, bool top, double x, double y)
{
    for (int index = 0; index < kButtons; ++index) {
        if (shown.button[index] && box(static_cast<Button>(index), top).contains(x, y))
            return index;
    }
    return -1;
}

// Where a skip lands: seconds from now, kept inside the media.
inline double skipTarget(const Biscotti::MediaElement& element, double seconds)
{
    double target = element.currentTime + seconds;
    if (std::isfinite(element.duration))
        target = std::min(target, element.duration);
    return std::max(0.0, target);
}

// A skip goes to the page's seekbackward or seekforward handler when it has one, and a tap on the
// timeline to its seekto handler. The handler seeks the way the page does, so the element's own
// seek is left to the buttons and keys that have no handler to ask.
inline bool skipsBySession(const Biscotti::MediaElement& element, double seconds)
{
    return seconds < 0 ? element.sessionSeekBack : element.sessionSeekForward;
}

inline bool clickSeeksBySession(const Biscotti::MediaElement& element)
{
    return element.sessionSeekTo && seeks(element);
}

// What previous or next does: the page's media session handler when it has one, which runs the
// page's own list, otherwise the element step places along the page's marked list.
struct Step {
    bool session { false };
    uint64_t element { 0 };
};

inline Step step(const Biscotti::MediaElement& element, const std::vector<Biscotti::MediaElement>& elements, int direction)
{
    if (direction < 0 ? element.sessionPrevious : element.sessionNext)
        return { true, 0 };
    return { false, neighbor(elements, element, direction) };
}

// A Wii Remote pointing at x, y, 0 to 1 across the TV, in the GamePad's pixels, which the TV's copy
// of the bar is drawn in at the TV's size.
inline void fromTv(double x, double y, double& padX, double& padY)
{
    padX = x * kScreenWidth;
    padY = y * kScreenHeight;
}

} // namespace PlayerTransport
} // namespace BiscottiWeb
