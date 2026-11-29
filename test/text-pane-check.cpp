// Mac check of Scene's text panes against their fields in the spec: a pane of two or three lines of
// H is drawn with Cairo and the bottom of each line's ink is compared with where the spec puts its
// baseline, which comes from the pane's vertical origin, line height and line spacing. Another check
// moves a pane's characters apart by its character spacing. Needs MacPorts' cairo.
#include "BitmapText.h"
#include "BookPageL.h"
#include "BookmarkPanel_01.h"
#include "BtnDialog_00.h"
#include "DText2Btn.h"
#include "DTextUpload.h"
#include "Scene.h"
#include "StartPage.h"
#include "WdwText2Line.h"

#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

using namespace BiscottiWeb;
using namespace browser_ui;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

// A glyph's advance in barimonoL, in the font's own pixels.
static float l_advance(char code)
{
    Bffnt::Glyph glyph;
    return bitmapFonts().get(2)->glyph(static_cast<uint32_t>(code), glyph) ? glyph.advance : 0;
}

// The text image the scene drew for the pane, the last image quad of the pane's own.
static const Image* textImage(Scene& scene, std::vector<Quad>& quads)
{
    quads.clear();
    scene.emit(quads, 0, 0);
    const Image* found = nullptr;
    for (const Quad& quad : quads) {
        if (quad.image)
            found = quad.image;
    }
    return found;
}

// Rows with ink, as runs of [first, last].
static std::vector<std::pair<int, int>> inkRuns(const Image& image)
{
    std::vector<std::pair<int, int>> runs;
    for (int y = 0; y < image.height; ++y) {
        bool ink = false;
        for (int x = 0; x < image.width && !ink; ++x)
            ink = image.rgba[(static_cast<size_t>(y) * image.width + x) * 4 + 3] >= 128;
        if (!ink)
            continue;
        if (!runs.empty() && runs.back().second == y - 1)
            runs.back().second = y;
        else
            runs.push_back({ y, y });
    }
    return runs;
}

static void columns(const Image& image, int& left, int& right)
{
    left = image.width;
    right = -1;
    for (int y = 0; y < image.height; ++y) {
        for (int x = 0; x < image.width; ++x) {
            if (image.rgba[(static_cast<size_t>(y) * image.width + x) * 4 + 3] >= 128) {
                left = std::min(left, x);
                right = std::max(right, x);
            }
        }
    }
}

// Lines of H in the pane. The spec's baseline for line k is the block's first top, from the pane's
// top, center or bottom, plus k pitches plus the ascent.
static void baselines(const char* name, const browser_ui::Layout& layout, int pane, int lines, int animation = -1)
{
    Scene scene(layout);
    if (animation >= 0)
        scene.animate(animation);
    const auto& info = layout.panes[pane];
    const auto& style = layout.texts[info.text];
    std::string text;
    for (int line = 0; line < lines; ++line)
        text += line ? "\nH" : "H";
    scene.setText(pane, text);
    std::vector<Quad> quads;
    const Image* image = textImage(scene, quads);
    CHECK(image);
    if (!image)
        return;
    // The pane's scale as drawn, 1 unless a parent scales it.
    float scale = image->height / info.height;
    float lineHeight = style.linePx * scale;
    float lineSpace = style.lineSpace * scale;
    float ascent = style.ascentPx * scale;
    float block = lines * lineHeight + (lines - 1) * lineSpace;
    float first = image->height - block;
    if (style.alignY == browser_ui::OriginY::Top)
        first = 0;
    else if (style.alignY == browser_ui::OriginY::Center)
        first /= 2;
    auto runs = inkRuns(*image);
    std::printf("%s: %zu runs, scale %.3f, line %.2f space %.2f, first %.2f\n", name, runs.size(), scale, lineHeight, lineSpace, first);
    CHECK(static_cast<int>(runs.size()) == lines);
    for (size_t line = 0; line < runs.size() && static_cast<int>(line) < lines; ++line) {
        float baseline = first + line * (lineHeight + lineSpace) + ascent;
        // The last row of ink is the one just above the baseline.
        float found = runs[line].second + 1;
        std::printf("  line %zu: baseline %.2f, ink ends at %.0f\n", line, baseline, found);
        CHECK(std::fabs(found - baseline) <= 1.5f);
    }
}

int main()
{
    // Top: the first line starts at the pane's top and the second a line height and 11 under it.
    baselines("WdwText2Line T_TWindow top, space 11", WdwText2Line::kLayout, WdwText2Line::T_TWindow, 2);
    // Center, with a line space of 8 splitting the block's extra height both ways.
    baselines("DText2Btn T_TextBox center, space 8", DText2Btn::kLayout, DText2Btn::T_TextBox, 3);
    // Bottom, one line.
    baselines("DTextUpload T_TextBox_01 bottom", DTextUpload::kLayout, DTextUpload::T_TextBox_01, 1);
    // A bottom line taller than its pane hangs above it.
    baselines("BookmarkPanel_01 T_Title bottom", BookmarkPanel_01::kLayout, BookmarkPanel_01::T_Title, 1, BookmarkPanel_01::Anim_In);
    baselines("BookPageL T_PageNumber top", BookPageL::kLayout, BookPageL::T_PageNumber, 1);

    // Character spacing: BtnDialog_00 adds 1 px after each glyph, StartPage's clock is a bitmap
    // font in the console and takes none. Ten Hs are nine spacings wider between their first and
    // last ink than one H plus the nine advances, which textWidth counts with a spacing each.
    {
        const int pane = BtnDialog_00::T_BtnDialog;
        const auto& style = BtnDialog_00::kLayout.texts[BtnDialog_00::kLayout.panes[pane].text];
        CHECK(style.charSpace == 1 && !style.bitmapFont);
        int span[2] { };
        float width[2] { };
        const char* texts[2] = { "H", "HHHHHHHHHH" };
        for (int index = 0; index < 2; ++index) {
            Scene scene(BtnDialog_00::kLayout);
            width[index] = scene.textWidth(pane, texts[index]);
            scene.setText(pane, texts[index]);
            std::vector<Quad> quads;
            const Image* image = textImage(scene, quads);
            CHECK(image);
            if (!image)
                return 1;
            int left, right;
            columns(*image, left, right);
            span[index] = right - left + 1;
        }
        float expected = width[1] - width[0] + span[0];
        std::printf("BtnDialog_00: ten Hs span %d px, expected %.2f\n", span[1], expected);
        CHECK(std::fabs(span[1] - expected) <= 1.5f);
    }
    {
        const auto& time = StartPage::kLayout.texts[StartPage::kLayout.panes[StartPage::T_Time].text];
        CHECK(time.charSpace == -4 && time.bitmapFont);
    }

    {
        // The clock and date in the browser's own digit fonts, loaded from the kit's copies.
        auto readFont = [](const char* name) {
            std::ifstream in(std::string("../../reference/browser-ui/vendor/fonts/") + name, std::ios::binary);
            return std::vector<uint8_t>((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        };
        auto medium = readFont("initial_086000.bffnt");
        auto large = readFont("initial_09a000.bffnt");
        std::string why;
        CHECK(bitmapFonts().set(1, medium.data(), medium.size(), why) && bitmapFonts().set(2, large.data(), large.size(), why));
        const auto& time = StartPage::kLayout.texts[StartPage::kLayout.panes[StartPage::T_Time].text];
        const auto& date = StartPage::kLayout.texts[StartPage::kLayout.panes[StartPage::T_Date].text];
        CHECK(time.bitmapFont == 2 && date.bitmapFont == 1);
        {
            Scene scene(StartPage::kLayout);
            scene.setText(StartPage::T_Time, "11:12");
            // Each of the five glyphs at the layout's 0.42 of the font, less 4 px after each.
            float expected = (2 * l_advance('1') + l_advance(':') + l_advance('2') + l_advance('1')) * 0.42f - 5 * 4;
            float width = scene.textWidth(StartPage::T_Time, "11:12");
            std::printf("StartPage T_Time: 11:12 is %.2f wide in barimonoL, expected %.2f\n", width, expected);
            CHECK(std::fabs(width - expected) < 0.01f);
            std::vector<Quad> quads;
            const Image* image = textImage(scene, quads);
            CHECK(image);
            if (image) {
                int left, right;
                columns(*image, left, right);
                auto runs = inkRuns(*image);
                std::printf("StartPage T_Time ink: columns %d-%d of %d, rows %d-%d of %d\n", left, right, image->width, runs.empty() ? -1 : runs.front().first,
                    runs.empty() ? -1 : runs.back().second, image->height);
                CHECK(!runs.empty() && right > left);
                // Centered in the pane, within a glyph's side room.
                CHECK(std::fabs((left + right) / 2.0f - image->width / 2.0f) < 8);
                // The digits are about 0.42 of a 117 px cell tall, 49 px, from their top.
                CHECK(!runs.empty() && runs.back().second - runs.front().first > 40 && runs.back().second - runs.front().first < 52);
                // The pane's color, not the font's.
                bool colored = false;
                for (size_t at = 0; at + 3 < image->rgba.size(); at += 4)
                    colored |= image->rgba[at + 3] == 255 && image->rgba[at] == 50 && image->rgba[at + 1] == 50 && image->rgba[at + 2] == 50;
                CHECK(colored);
            }
        }
        {
            // A character the font hasn't got keeps the whole pane in the console's font.
            Scene scene(StartPage::kLayout);
            float with = scene.textWidth(StartPage::T_Time, "11:12");
            float without = scene.textWidth(StartPage::T_Time, "11:1a");
            CHECK(std::fabs(with - without) > 0.5f);
            scene.setText(StartPage::T_Time, "11:1a");
            std::vector<Quad> quads;
            CHECK(textImage(scene, quads));
        }
        bitmapFonts().clear();
    }

    if (failures)
        return 1;
    std::printf("text-pane-check: ok\n");
    return 0;
}
