// A text pane's shadow, as the layouts give it: the same text drawn first, moved by an offset in
// the pane's own pixels, y down, in its own top and bottom colors at the pane's alpha. The browser's
// buttons use it for a white line under their dark labels. A shadow scaled to nothing draws nothing,
// and the glyph scale is left out otherwise, since every other shadow in the layouts is at 1.

#pragma once

#include "BrowserUi.h"

namespace BiscottiWeb {

struct TextShadow {
    float x { 0 };
    float y { 0 };
    // Top and bottom, 0 to 1.
    float colors[2][4] { };
};

// The shadow a text pane draws, false for one without.
inline bool textShadow(const browser_ui::Text& text, TextShadow& shadow)
{
    if (!text.shadow || text.shadowScaleX <= 0 || text.shadowScaleY <= 0)
        return false;
    shadow.x = text.shadowX;
    shadow.y = text.shadowY;
    const browser_ui::Rgba* colors[2] = { &text.shadowTop, &text.shadowBottom };
    for (int row = 0; row < 2; ++row) {
        shadow.colors[row][0] = colors[row]->r / 255.0f;
        shadow.colors[row][1] = colors[row]->g / 255.0f;
        shadow.colors[row][2] = colors[row]->b / 255.0f;
        shadow.colors[row][3] = colors[row]->a / 255.0f;
    }
    return true;
}

} // namespace BiscottiWeb
