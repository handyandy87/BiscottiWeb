// How a quad blends, from its material's blend, and the pixels that go with each: UniversalPanes'
// spare pictures carry alpha over, color put in place, and premultiplied alpha over.

#pragma once

#include <cstddef>
#include <cstdint>

namespace BiscottiWeb {

// Which of UniversalPanes' pictures a picture code draws takes its material from.
enum class SparePane {
    // P_Default: straight alpha over.
    Default,
    // P_DirectAlpha: color and alpha put in place of what's there.
    DirectAlpha,
    // P_PremultipliedAlpha: color already times its alpha, over what's there.
    PremultipliedAlpha,
};

enum class BlendKind {
    Over,
    Add,
    Multiply,
    Premultiplied,
    Replace,
    // Writes only alpha, for masking later panes, so it isn't drawn.
    MaskOnly,
};

// A material's blend as a kind, with add for an Add op. Factor is browser_ui::BlendFactor or one
// with the same names. One without a blend, and any other rare one, is alpha over.
template<typename Factor>
BlendKind blendKind(bool used, bool add, Factor source, Factor destination)
{
    if (!used || !add)
        return BlendKind::Over;
    if ((source == Factor::Zero && destination == Factor::SrcColor) || (source == Factor::DstColor && destination == Factor::Zero))
        return BlendKind::Multiply;
    if (source == Factor::SrcAlpha && destination == Factor::One)
        return BlendKind::Add;
    if (source == Factor::One && destination == Factor::InvSrcAlpha)
        return BlendKind::Premultiplied;
    if (source == Factor::One && destination == Factor::Zero)
        return BlendKind::Replace;
    if (source == Factor::Zero && destination == Factor::One)
        return BlendKind::MaskOnly;
    return BlendKind::Over;
}

// A corner's color for a premultiplied quad: red, green and blue times its alpha too, so a fading
// pane takes the texel's color down with its alpha.
inline void premultiplyCorner(float color[4])
{
    for (int channel = 0; channel < 3; ++channel)
        color[channel] *= color[3];
}

// Premultiplied ARGB words in native byte order, a page icon's, as RGBA bytes: kept premultiplied
// for a premultiplied quad, or made straight for alpha over, which loses the low bits of a faint
// pixel's color.
inline void iconBytes(const uint32_t* pixels, size_t count, bool premultiplied, uint8_t* rgba)
{
    for (size_t index = 0; index < count; ++index) {
        uint32_t pixel = pixels[index];
        uint32_t alpha = pixel >> 24;
        auto channel = [&](int shift) -> uint8_t {
            uint32_t value = (pixel >> shift) & 0xff;
            if (premultiplied)
                return static_cast<uint8_t>(value);
            return alpha ? static_cast<uint8_t>(value * 255 / alpha > 255 ? 255 : value * 255 / alpha) : 0;
        };
        rgba[index * 4] = channel(16);
        rgba[index * 4 + 1] = channel(8);
        rgba[index * 4 + 2] = channel(0);
        rgba[index * 4 + 3] = static_cast<uint8_t>(alpha);
    }
}

} // namespace BiscottiWeb
