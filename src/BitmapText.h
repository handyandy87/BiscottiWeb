// Text set in the browser's bitmap digit fonts: which fonts are loaded, a line's glyphs and width,
// and a line drawn into straight RGBA. The size is the line's height over the font's line feed,
// which is how the layouts' font sizes scale it. Plain C++, so the Mac checks it.

#pragma once

#include "Bffnt.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

namespace BiscottiWeb {

// barimonoM and barimonoL, the ones the layouts' text panes name as 1 and 2. A font that didn't load
// is null and its panes stay in the console's font.
class BitmapFonts {
public:
    // False with why when bytes isn't a font this reads.
    bool set(int which, const uint8_t* bytes, size_t size, std::string& why)
    {
        if (which < 1 || which > 2) {
            why = "no such font";
            return false;
        }
        return m_fonts[which - 1].load(bytes, size, why);
    }
    const Bffnt* get(int which) const
    {
        return which >= 1 && which <= 2 && m_fonts[which - 1].loaded() ? &m_fonts[which - 1] : nullptr;
    }
    void clear() { m_fonts[0] = Bffnt(); m_fonts[1] = Bffnt(); }

private:
    Bffnt m_fonts[2];
};

// The fonts the app drew with, set once at start.
inline BitmapFonts& bitmapFonts()
{
    static BitmapFonts fonts;
    return fonts;
}

// The line's glyphs, false if any character isn't in the font, so the line stays in the console's.
inline bool bitmapGlyphs(const Bffnt& font, const std::string& text, std::vector<Bffnt::Glyph>& glyphs)
{
    glyphs.clear();
    for (size_t at = 0; at < text.size();) {
        unsigned char lead = text[at];
        uint32_t code = lead;
        size_t length = 1;
        if (lead >= 0xc0) {
            length = lead >= 0xf0 ? 4 : lead >= 0xe0 ? 3 : 2;
            code = lead & (0x3f >> (length - 1));
            if (at + length > text.size())
                return false;
            for (size_t i = 1; i < length; ++i)
                code = code << 6 | (static_cast<unsigned char>(text[at + i]) & 0x3f);
        }
        Bffnt::Glyph glyph;
        if (!font.glyph(code, glyph))
            return false;
        glyphs.push_back(glyph);
        at += length;
    }
    return true;
}

// Whether every line of text, split at newlines, is all in the font.
inline bool bitmapCovers(const Bffnt& font, const std::string& text)
{
    std::vector<Bffnt::Glyph> glyphs;
    for (size_t at = 0; at <= text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos)
            end = text.size();
        if (!bitmapGlyphs(font, text.substr(at, end - at), glyphs))
            return false;
        at = end + 1;
    }
    return true;
}

// How wide the line is: each glyph's advance at scale plus charSpace after it.
inline float bitmapLineWidth(const std::vector<Bffnt::Glyph>& glyphs, float scale, float charSpace)
{
    float width = 0;
    for (const auto& glyph : glyphs)
        width += glyph.advance * scale + charSpace;
    return width;
}

// Draws the glyphs with the pen's left edge at x and the line's top at lineTop, each pixel the
// color run from top at lineTop to bottom at lineTop + lineHeight, over what's in rgba, which is
// width by height straight RGBA.
inline void drawBitmapLine(const Bffnt& font, const std::vector<Bffnt::Glyph>& glyphs, float scale, float charSpace, float x, float lineTop,
    float lineHeight, const float top[4], const float bottom[4], int width, int height, std::vector<uint8_t>& rgba)
{
    int taps = std::max(1, static_cast<int>(std::ceil(1 / scale)));
    float pen = x;
    for (const auto& glyph : glyphs) {
        float left = pen + glyph.left * scale;
        float up = lineTop + font.cellTop() * scale;
        float boxWidth = glyph.width * scale;
        float boxHeight = font.cellHeight() * scale;
        int x0 = std::max(0, static_cast<int>(std::floor(left)));
        int x1 = std::min(width, static_cast<int>(std::ceil(left + boxWidth)));
        int y0 = std::max(0, static_cast<int>(std::floor(up)));
        int y1 = std::min(height, static_cast<int>(std::ceil(up + boxHeight)));
        for (int py = y0; py < y1; ++py) {
            float blend = lineHeight > 0 ? std::clamp((py + 0.5f - lineTop) / lineHeight, 0.0f, 1.0f) : 0;
            for (int px = x0; px < x1; ++px) {
                // The pixel's footprint in the cell, averaged over taps by taps points.
                float sum = 0;
                int count = 0;
                for (int ty = 0; ty < taps; ++ty) {
                    for (int tx = 0; tx < taps; ++tx) {
                        float sx = (px + (tx + 0.5f) / taps - left) / scale;
                        float sy = (py + (ty + 0.5f) / taps - up) / scale;
                        ++count;
                        if (sx < 0 || sy < 0 || sx >= glyph.width)
                            continue;
                        sum += font.coverage(glyph, static_cast<int>(sx), static_cast<int>(sy));
                    }
                }
                float cover = sum / count / 255;
                float alpha = cover * (top[3] + (bottom[3] - top[3]) * blend);
                if (alpha <= 0)
                    continue;
                uint8_t* out = &rgba[(static_cast<size_t>(py) * width + px) * 4];
                float below = out[3] / 255.0f;
                float outAlpha = alpha + below * (1 - alpha);
                for (int channel = 0; channel < 3; ++channel) {
                    float color = top[channel] + (bottom[channel] - top[channel]) * blend;
                    out[channel] = static_cast<uint8_t>(std::clamp((color * alpha + out[channel] / 255.0f * below * (1 - alpha)) / outAlpha, 0.0f, 1.0f) * 255 + 0.5f);
                }
                out[3] = static_cast<uint8_t>(std::clamp(outAlpha, 0.0f, 1.0f) * 255 + 0.5f);
            }
        }
        pen += glyph.advance * scale + charSpace;
    }
}

} // namespace BiscottiWeb
