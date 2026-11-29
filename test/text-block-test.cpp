// Mac checks of TextBlock.h on the generated layouts: where the first line of a text pane starts
// for each vertical origin, with the line spacing the pane carries.
#include "BookmarkPanel_01.h"
#include "DText2Btn.h"
#include "DTextUpload.h"
#include "StartPage.h"
#include "TextBlock.h"
#include "WdwText2Line.h"

#include <cstdio>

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

static const Pane& paneOf(const Layout& layout, int pane)
{
    return layout.panes[pane];
}

static const Text& textOf(const Layout& layout, int pane)
{
    return layout.texts[layout.panes[pane].text];
}

static bool near(float a, float b)
{
    return a > b - 0.01f && a < b + 0.01f;
}

int main()
{
    // The spec's two-line pane: 2 x 27.72 + 11 fits its 67 px, from the top.
    {
        const auto& pane = paneOf(WdwText2Line::kLayout, WdwText2Line::T_TWindow);
        const auto& text = textOf(WdwText2Line::kLayout, WdwText2Line::T_TWindow);
        CHECK(text.alignY == OriginY::Top && near(text.lineSpace, 11));
        TextBlock block = textBlock(text.alignY, pane.height, 2, text.linePx, text.lineSpace);
        CHECK(near(block.first, 0));
        CHECK(near(block.pitch, 38.72f));
        CHECK(block.first + block.pitch + text.linePx <= pane.height);
    }
    // Center splits what the block leaves over: 3 x 33.92 + 2 x 8 in 300.
    {
        const auto& pane = paneOf(DText2Btn::kLayout, DText2Btn::T_TextBox);
        const auto& text = textOf(DText2Btn::kLayout, DText2Btn::T_TextBox);
        CHECK(text.alignY == OriginY::Center && near(text.lineSpace, 8));
        TextBlock block = textBlock(text.alignY, pane.height, 3, text.linePx, text.lineSpace);
        CHECK(near(block.first, (300 - (3 * 33.92f + 16)) / 2));
        CHECK(near(block.pitch, 41.92f));
    }
    // Bottom ends the last line at the pane's bottom.
    {
        const auto& pane = paneOf(DTextUpload::kLayout, DTextUpload::T_TextBox_01);
        const auto& text = textOf(DTextUpload::kLayout, DTextUpload::T_TextBox_01);
        CHECK(text.alignY == OriginY::Bottom);
        TextBlock block = textBlock(text.alignY, pane.height, 1, text.linePx, text.lineSpace);
        CHECK(near(block.first, 90 - 33.92f));
        block = textBlock(text.alignY, pane.height, 2, text.linePx, text.lineSpace);
        CHECK(near(block.first + block.pitch + text.linePx, 90));
    }
    // A line taller than the pane hangs above it for a bottom origin, below it for a top one.
    {
        const auto& pane = paneOf(BookmarkPanel_01::kLayout, BookmarkPanel_01::T_Title);
        const auto& text = textOf(BookmarkPanel_01::kLayout, BookmarkPanel_01::T_Title);
        CHECK(text.alignY == OriginY::Bottom);
        CHECK(near(textBlock(text.alignY, pane.height, 1, text.linePx, 0).first, pane.height - text.linePx));
        CHECK(textBlock(OriginY::Top, pane.height, 1, text.linePx, 0).first == 0);
        CHECK(textBlock(OriginY::Center, 30, 1, 64, 0).first == -17);
    }
    // The clock's font is a bitmap one.
    CHECK(textOf(StartPage::kLayout, StartPage::T_Time).bitmapFont);
    CHECK(!textOf(WdwText2Line::kLayout, WdwText2Line::T_TWindow).bitmapFont);
    CHECK(near(textLineWidth(100, 5, -4), 80));
    CHECK(near(textLineWidth(100, 5, 0), 100));

    if (failures)
        return 1;
    std::printf("text-block-test: ok\n");
    return 0;
}
