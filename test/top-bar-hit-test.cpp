// The top bar's corner buttons on the real layout, posed the way Shell poses them at rest: where a touch
// below the bar's own 32 pixels lands before and after the buttons' reach grows. Needs MacPorts' cairo.
// With a directory as the first argument, the start page's bar is also written to DIR/quads.txt for settings-render.py to draw.
//   top-bar-hit-test
#include "StockMessages.h"

#include "DummyTopBarDrc.h"
#include "PadNav.h"
#include "QuadDump.h"
#include "Scene.h"
#include "TopBar.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

using namespace BiscottiWeb;

// Shell.h's, which pulls in the console's headers.
constexpr int kGamePadWidth = 854;
constexpr int kGamePadHeight = 480;
constexpr int kTopBarHeight = 32;

static int failures;

#define CHECK(condition)                                                        \
    do {                                                                        \
        if (!(condition)) {                                                     \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                         \
        }                                                                       \
    } while (0)

static bool hits(const Scene& bar, const PanePoint& at, int pane, int limit, int x, int y)
{
    auto rect = bar.paneRect(pane, at.x, at.y);
    return topBarButtonHit(rect.x, rect.y, rect.width, rect.height, limit, x, y);
}

int main(int argc, char** argv)
{
    if (!loadStockMessages())
        return 0;
    namespace T = browser_ui::TopBar;
    Scene bar(T::kLayout);
    PanePoint at = Scene(browser_ui::DummyTopBarDrc::kLayout).origin(browser_ui::DummyTopBarDrc::N_Trans, kGamePadWidth / 2.0f, kGamePadHeight / 2.0f);
    for (bool onStartPage : { true, false }) {
        bar.reset();
        std::vector<int> startPagePair { T::N_AnimQuit, T::N_AnimConfig };
        std::vector<int> webPagePair { T::N_AnimStartPage, T::N_AnimStopReload };
        bar.animate(T::Anim_BtnIn, -1, onStartPage ? startPagePair : webPagePair);
        bar.animate(T::Anim_BtnOut, -1, onStartPage ? webPagePair : startPagePair);
        if (const char* dump = argc > 1 ? argv[1] : nullptr; dump && onStartPage) {
            std::vector<Quad> quads;
            bar.setVisible(T::P_Vino, false);
            bar.setText(T::T_Quit, "Close");
            bar.setText(T::T_Config, "Settings");
            bar.emit(quads, at.x, at.y);
            dumpQuads(dump, quads);
        }
        int left = onStartPage ? T::B_Quit : T::B_StartPage;
        int right = onStartPage ? T::B_Config : T::B_StopReloadBtn;
        for (int pane : { left, right }) {
            auto rect = bar.paneRect(pane, at.x, at.y);
            std::printf("%s pane %d: x %d y %d w %d h %d\n", onStartPage ? "start page" : "web page", pane, rect.x, rect.y, rect.width, rect.height);
            int x = rect.x + rect.width / 2;
            int y = 40;
            // Before: a touch at y = 40 is under the bar's 32 and misses. After: it lands on the button.
            CHECK(!hits(bar, at, pane, kTopBarHeight, x, y));
            CHECK(hits(bar, at, pane, kTopBarTouchHeight, x, y));
            CHECK(hits(bar, at, pane, kTopBarTouchHeight, x, 20));
            CHECK(hits(bar, at, pane, kTopBarTouchHeight, x, kTopBarTouchHeight - 1));
            CHECK(!hits(bar, at, pane, kTopBarTouchHeight, x, kTopBarTouchHeight));
        }
        // The field and the page info button keep their own height.
        for (int pane : { T::B_Url, T::B_PageInfo }) {
            auto rect = bar.paneRect(pane, at.x, at.y);
            std::printf("pane %d: x %d y %d w %d h %d\n", pane, rect.x, rect.y, rect.width, rect.height);
            int x = rect.x + rect.width / 2;
            CHECK(!hits(bar, at, pane, kTopBarHeight, x, 40));
            CHECK(hits(bar, at, pane, kTopBarHeight, x, 20));
        }
    }
    if (failures)
        std::printf("%d failed\n", failures);
    else
        std::printf("top-bar-hit-test: all passed\n");
    return failures ? 1 : 0;
}
