// Mac checks of PageDrag.h: which drags scroll the page and which go to it as the mouse.
#include "../src/PageDrag.h"

#include <cstdio>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

int main()
{
    // OpenStreetMap: Leaflet's map pane has touch-action: none, so a drag either way pans the map.
    DragStart map { TouchPan::None, true, true, false };
    CHECK(dragUse(true, map, 40, 3) == DragUse::Page);
    CHECK(dragUse(true, map, -2, -30) == DragUse::Page);
    CHECK(dragUse(true, map, 14, 14) == DragUse::Page);
    // Off, it scrolls as before.
    CHECK(dragUse(false, map, 40, 3) == DragUse::Scroll);

    // A list that scrolls up and down: a drag along it scrolls it.
    DragStart list { TouchPan::Auto, false, true, false };
    CHECK(dragUse(true, list, 2, -40) == DragUse::Scroll);
    // Sideways it has no room, so the page gets the drag.
    CHECK(dragUse(true, list, 40, 2) == DragUse::Page);

    // Text, even where nothing has room, scrolls (or does nothing) and never drags out a selection.
    DragStart text { TouchPan::Auto, false, false, true };
    CHECK(dragUse(true, text, 30, 0) == DragUse::Scroll);
    CHECK(dragUse(true, text, 0, 30) == DragUse::Scroll);

    // touch-action: pan-y, a carousel say: up and down scrolls, sideways is the page's.
    DragStart panY { TouchPan::Y, true, true, false };
    CHECK(dragUse(true, panY, 3, 30) == DragUse::Scroll);
    CHECK(dragUse(true, panY, -30, 3) == DragUse::Page);
    // And pan-x the other way round.
    DragStart panX { TouchPan::X, true, true, false };
    CHECK(dragUse(true, panX, 30, 3) == DragUse::Scroll);
    CHECK(dragUse(true, panX, 3, 30) == DragUse::Page);

    // An ordinary page that scrolls, with room not known: it scrolls.
    DragStart page;
    CHECK(dragUse(true, page, 0, -50) == DragUse::Scroll);
    CHECK(dragUse(true, page, 50, 0) == DragUse::Scroll);
    // A page that fills the screen and can't move: the page gets the drag.
    DragStart still { TouchPan::Auto, false, false, false };
    CHECK(dragUse(true, still, 0, -50) == DragUse::Page);

    CHECK(dragUseName(DragUse::Page)[0] == 'p');

    if (failures) {
        std::printf("page-drag-test: %d failed\n", failures);
        return 1;
    }
    std::printf("page-drag-test: ok\n");
    return 0;
}
