// Where a text pane's lines sit, from the pane's own fields: the block of lines is N line heights
// plus N - 1 line spacings tall, lined up to the pane's top, center or bottom, and each line starts
// one line height plus one line spacing under the one before. Everything is in pixels, y down.

#pragma once

#include "BrowserUi.h"

namespace BiscottiWeb {

struct TextBlock {
    // The top of the first line, from the top of the pane. Negative when the block is taller than
    // the pane and the origin is center or bottom.
    float first { 0 };
    // From one line's top to the next.
    float pitch { 0 };
};

inline TextBlock textBlock(browser_ui::OriginY origin, float paneHeight, int lines, float lineHeight, float lineSpace)
{
    float block = lines * lineHeight + (lines - 1) * lineSpace;
    float first = origin == browser_ui::OriginY::Top ? 0 : origin == browser_ui::OriginY::Bottom ? paneHeight - block : (paneHeight - block) / 2;
    return { first, lineHeight + lineSpace };
}

// A line's width with the pane's character spacing: one more spacing after each of its glyphs.
inline float textLineWidth(float advance, int glyphs, float charSpace)
{
    return advance + glyphs * charSpace;
}

} // namespace BiscottiWeb
