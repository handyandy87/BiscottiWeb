// The start page's date and time in the browser's digit fonts. The page can't use a bitmap font, so
// each of the two texts gets a strip of its glyphs drawn here, in the pane's color at twice the
// layout's size, and the page's script lays them out with the advances and spacing the layout
// gives. Plain C++ over BitmapText.h, so the Mac checks it; the caller encodes the strips as PNG.

#pragma once

#include "BitmapText.h"
#include "BrowserUi.h"
#include "TextBlock.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace BiscottiWeb {

struct DigitStrip {
    int width { 0 };
    int height { 0 };
    // Straight RGBA, width by height.
    std::vector<uint8_t> rgba;
    // The strip's size in the page's pixels, and where its glyphs' tops are under the text's pane top.
    float cssWidth { 0 };
    float cssHeight { 0 };
    float top { 0 };
    // The entries of a JSON object, "0":[x, width, margin] each: the glyph's cell in the strip and
    // what to add after it to reach the next glyph, all in the page's pixels.
    std::string glyphs;
};

constexpr int kDigitDensity = 2;

// The start page's two texts as the StartPage layout has them: which font, what the page can say in
// it, the pane's line height, line space and character space in pixels, its height and vertical
// origin, and its color. The layout isn't in the app, so the Mac check holds these to it.
struct StartDigitsSpec {
    const char* key;
    int font;
    const char* chars;
    float lineHeight, lineSpace, charSpace;
    browser_ui::OriginY origin;
    float paneHeight;
    uint8_t color[3];
};
constexpr StartDigitsSpec kStartDigits[] = {
    { "date", 1, "0123456789/", 33.92f, 0, 1, browser_ui::OriginY::Center, 33, { 178, 178, 178 } },
    { "time", 2, "0123456789:", 50.4f, 0, -4, browser_ui::OriginY::Center, 95, { 50, 50, 50 } },
};

// The glyphs of chars in one row, for a pane of paneHeight whose text has lineHeight, charSpace
// and a vertical origin, in color 0 to 255.
inline DigitStrip makeDigitStrip(const Bffnt& font, const std::string& chars, float lineHeight, float lineSpace, float charSpace,
    browser_ui::OriginY origin, float paneHeight, const uint8_t color[3])
{
    DigitStrip strip;
    float scale = lineHeight / font.lineFeed();
    float drawn = scale * kDigitDensity;
    struct Cell {
        char code;
        Bffnt::Glyph glyph;
        int x, width;
    };
    std::vector<Cell> cells;
    int x = 0;
    for (char code : chars) {
        Cell cell { code, { }, x, 0 };
        if (!font.glyph(static_cast<unsigned char>(code), cell.glyph))
            continue;
        cell.width = static_cast<int>(std::ceil(std::max(cell.glyph.advance, cell.glyph.left + cell.glyph.width) * drawn)) + 1;
        x += cell.width;
        cells.push_back(cell);
    }
    strip.width = std::max(1, x);
    strip.height = static_cast<int>(std::ceil((font.cellTop() * scale + font.cellHeight() * scale) * kDigitDensity)) + 1;
    strip.rgba.assign(static_cast<size_t>(strip.width) * strip.height * 4, 0);
    float ink[4] = { color[0] / 255.0f, color[1] / 255.0f, color[2] / 255.0f, 1 };
    for (const Cell& cell : cells) {
        drawBitmapLine(font, { cell.glyph }, drawn, 0, static_cast<float>(cell.x), 0, static_cast<float>(strip.height), ink, ink, strip.width, strip.height,
            strip.rgba);
        char entry[96];
        snprintf(entry, sizeof entry, "%s\"%c\":[%.3f,%.3f,%.3f]", strip.glyphs.empty() ? "" : ",", cell.code,
            static_cast<float>(cell.x) / kDigitDensity, static_cast<float>(cell.width) / kDigitDensity,
            cell.glyph.advance * scale + charSpace - static_cast<float>(cell.width) / kDigitDensity);
        strip.glyphs += entry;
    }
    strip.cssWidth = static_cast<float>(strip.width) / kDigitDensity;
    strip.cssHeight = static_cast<float>(strip.height) / kDigitDensity;
    strip.top = textBlock(origin, paneHeight, 1, lineHeight, lineSpace).first;
    return strip;
}

// One text's entry in the page's object: "date":{...}. url is the strip as a data: URL.
inline std::string digitEntry(const char* name, const DigitStrip& strip, const std::string& url)
{
    char numbers[160];
    snprintf(numbers, sizeof numbers, "\"w\":%.3f,\"h\":%.3f,\"top\":%.3f,", strip.cssWidth, strip.cssHeight, strip.top);
    return std::string("\"") + name + "\":{\"url\":\"" + url + "\"," + numbers + "\"g\":{" + strip.glyphs + "}}";
}

// The script the shell puts ahead of the start page's own, empty for no entries.
inline std::string startDigitsScript(const std::vector<std::string>& entries)
{
    if (entries.empty())
        return std::string();
    std::string body;
    for (const std::string& entry : entries)
        body += (body.empty() ? "" : ",") + entry;
    return "<script>var consoleDigits = {" + body + "};</script>";
}

} // namespace BiscottiWeb
