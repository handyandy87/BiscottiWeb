// Mac checks of TextShadow.h on the generated layouts: a button's label gets a white shadow 2 px
// under it, the title a faint black one 6 px under, the settings list's label none, and a shadow
// scaled to nothing none either.
#include "BtnBasic_00.h"
#include "BtnCornerLB.h"
#include "Config.h"
#include "InlineInputOverlay.h"
#include "TextShadow.h"
#include "Title_00.h"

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

static const browser_ui::Text& textOf(const browser_ui::Layout& layout, int pane)
{
    return layout.texts[layout.panes[pane].text];
}

static bool near(float a, float b)
{
    return a > b - 0.001f && a < b + 0.001f;
}

int main()
{
    TextShadow shadow;

    CHECK(textShadow(textOf(BtnBasic_00::kLayout, BtnBasic_00::T_BtnBasic_00), shadow));
    CHECK(near(shadow.x, 0) && near(shadow.y, 2));
    for (int row = 0; row < 2; ++row)
        CHECK(near(shadow.colors[row][0], 1) && near(shadow.colors[row][1], 1) && near(shadow.colors[row][2], 1) && near(shadow.colors[row][3], 1));

    CHECK(textShadow(textOf(BtnCornerLB::kLayout, BtnCornerLB::T_BtnCorner), shadow));
    CHECK(near(shadow.y, 2) && near(shadow.colors[0][0], 1));

    // Layouts give y up, the spec y down, so the title's shadow falls under it.
    CHECK(textShadow(textOf(Title_00::kLayout, Title_00::T_Title_00), shadow));
    CHECK(near(shadow.x, 0) && near(shadow.y, 6));
    CHECK(near(shadow.colors[0][0], 0) && near(shadow.colors[0][3], 20 / 255.0f));

    CHECK(!textShadow(textOf(Config::kLayout, Config::T_Se), shadow));

    // On, but at scale 0.
    const auto& selection = textOf(InlineInputOverlay::kLayout, InlineInputOverlay::T_StringSelection);
    CHECK(selection.shadow && selection.shadowScaleX == 0);
    CHECK(!textShadow(selection, shadow));

    if (failures)
        return 1;
    std::printf("text-shadow-test: ok\n");
    return 0;
}
