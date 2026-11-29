// Poses Image Preview's toolbar the way the app does, with Copy Image Location and Display grayed out
// or every button enabled, along the bottom and along the top, and writes each pose's quads to
// OUT/<name>.txt for test/tools/settings-render.py to draw.
//   viewer-render OUT

#include "StockMessages.h"

#include "QuadDump.h"
#include "ToolbarIv.h"
#include "ViewerToolbar.h"

#include <cstdio>
#include <string>

using namespace BiscottiWeb;

namespace {

bool pose(const std::string& dir, const char* name, bool top, bool full, ViewerButton pressed)
{
    Scene toolbar(browser_ui::ToolbarIv::kLayout);
    // Past the way in.
    poseViewerToolbar(toolbar, top, -1, 100, pressed, [full](ViewerButton button) { return full || (button != ViewerButton::CopyUrl && button != ViewerButton::Display); });
    std::vector<Quad> quads;
    toolbar.emit(quads, 427, 240);
    std::printf("viewer-render: %s, %zu quads\n", name, quads.size());
    return writeQuads(dir, std::string(name) + ".txt", quads);
}

} // namespace

int main(int argc, char** argv)
{
    if (!loadStockMessages())
        return 0;
    if (argc < 2) {
        std::fprintf(stderr, "usage: viewer-render OUT\n");
        return 1;
    }
    std::string dir = argv[1];
    return pose(dir, "before", false, false, ViewerButton::None) && pose(dir, "bottom", false, true, ViewerButton::None)
            && pose(dir, "top", true, true, ViewerButton::None) && pose(dir, "top-copy", true, true, ViewerButton::CopyUrl)
            && pose(dir, "bottom-display", false, true, ViewerButton::Display)
        ? 0
        : 1;
}
