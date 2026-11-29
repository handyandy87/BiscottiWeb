// Poses the Mii's tips balloon, the loupe's marks and the small ripple the way the app does and writes
// their quads to OUT/quads.txt for test/tools/settings-render.py to draw.
//   sweep-render OUT tips|loupe-tv|loupe-pad|ripple
#include "StockMessages.h"

#include "LoupePane.h"
#include "MiiTipsPane.h"
#include "QuadDump.h"
#include "TouchRipple.h"

#include <cstdio>
#include <cstring>
#include <string>

using namespace BiscottiWeb;

int main(int argc, char** argv)
{
    if (!loadStockMessages())
        return 0;
    if (argc < 3) {
        fprintf(stderr, "usage: sweep-render OUT tips|loupe-tv|loupe-pad|ripple\n");
        return 1;
    }
    std::string dir = argv[1];
    std::string what = argv[2];
    // The panes own the text images their quads point at, so they live until the dump.
    std::vector<Quad> quads;
    MiiTipsPane tips;
    LoupePane loupe;
    TouchRipple ripple(TouchRipple::Size::Control);
    if (what == "tips") {
        tips.show(kMiiTips[1], 0);
        tips.emit(quads, 427, 240, 2000);
    } else if (what == "loupe-tv" || what == "loupe-pad") {
        loupe.update(true, 0);
        loupe.setTilt(12);
        loupe.update(true, 1000);
        if (what == "loupe-tv")
            loupe.emitTv(quads, 640, 360, 1000);
        else
            loupe.emitGamePad(quads, 427, 240, 1000);
    } else if (what == "ripple") {
        ripple.tap(700, 450, { 0, 0, 854, 480 }, { 0, 0, 0, 0 }, 0);
        ripple.emit(false, quads, 4 * 1000 / 60.0);
    }
    if (!dumpQuads(dir, quads))
        return 1;
    printf("sweep-render: %zu quads in %s/quads.txt\n", quads.size(), dir.c_str());
    return 0;
}
