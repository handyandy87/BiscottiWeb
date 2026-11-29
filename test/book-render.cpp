// Poses the bookmark book's panel and cover the way the app does, at a frame of the animation that
// opens or closes it, and writes its quads to OUT/quads.txt for test/tools/settings-render.py to
// draw. The pages stay at rest.
//   book-render OUT first|open|chose|back FRAME
// first and open are the way in, the long one and the short, chose and back the way out after a
// bookmark is picked and after Back.

#include "StockMessages.h"

#include "BookCover.h"
#include "BookmarkPanel_01.h"
#include "QuadDump.h"

#include <cstdio>
#include <cstdlib>
#include <string>

using namespace BiscottiWeb;
namespace P = browser_ui::BookmarkPanel_01;
namespace C = browser_ui::BookCover;

int main(int argc, char** argv)
{
    if (!loadStockMessages())
        return 0;
    if (argc < 4) {
        fprintf(stderr, "usage: book-render OUT first|open|chose|back FRAME\n");
        return 2;
    }
    std::string dir = argv[1];
    std::string way = argv[2];
    float frame = static_cast<float>(atof(argv[3]));

    Scene panel(P::kLayout);
    panel.animate(way == "first" ? P::Anim_InFirst : way == "open" ? P::Anim_In : P::Anim_Out, frame);
    panel.setText(P::T_Title, stockText("Bookmark_Title", { "Mika" }));
    panel.setTextSize(P::T_Title, 0.5f);
    if (Scene* cover = panel.part(P::L_BookCover))
        cover->animate(way == "first" ? C::Anim_In_First : way == "open" ? C::Anim_In : way == "chose" ? C::Anim_OutYes : C::Anim_OutNo, frame);
    std::vector<Quad> quads;
    panel.emit(quads, panel.layout().width / 2, panel.layout().height / 2);
    if (!dumpQuads(dir, quads))
        return 1;
    printf("book-render: %zu quads in %s/quads.txt\n", quads.size(), dir.c_str());
    return 0;
}
