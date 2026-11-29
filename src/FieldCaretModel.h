// The caret in a field Biscotti Web draws itself: how far the text slides to keep it in view, where
// it is in the blink, and how many bytes of the text sit before it, as plain numbers the Mac
// checks.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <string>

namespace BiscottiWeb {

// The bar is 3 px wide.
constexpr double kCaretWidth = 3;

// The text's shift left, in pixels, that keeps a caret at caretX, its distance from the text's start,
// inside a field visibleWidth wide, moving as little as it takes from scroll.
inline double followCaret(double scroll, double caretX, double visibleWidth)
{
    scroll = std::max(scroll, 0.0);
    if (caretX - scroll < 0)
        return caretX;
    if (caretX + kCaretWidth - scroll > visibleWidth)
        return caretX + kCaretWidth - visibleWidth;
    return scroll;
}

// The frame of the caret's Blink animation, which restarts with each move so a caret being moved
// stays solid.
inline double caretBlinkFrame(double now, double movedAt, double blinkFrames)
{
    double frame = (now - movedAt) * 60 / 1000;
    return frame < 0 ? 0 : std::fmod(frame, blinkFrames);
}

// How many bytes of UTF-8 text the first characters take, all of it for a caret past the end.
inline size_t utf8Prefix(const std::string& text, size_t characters)
{
    size_t at = 0;
    while (at < text.size() && characters) {
        ++at;
        while (at < text.size() && (static_cast<unsigned char>(text[at]) & 0xC0) == 0x80)
            ++at;
        --characters;
    }
    return at;
}

} // namespace BiscottiWeb
