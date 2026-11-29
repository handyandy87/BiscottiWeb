// Mac checks of DropdownModel.h: where the list's rows, window, edges and bar sit for a short and a
// long list, what a touch lands on, the thumb, the cursor skipping what can't be picked, and the
// edges scrolling a row at a time.
#include "../src/DropdownModel.h"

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

static void shortList()
{
    // Three options: B_Window's 453x220, rows at 170, 240 and 310, no bar and no edges.
    DropdownGeometry list(3);
    CHECK(list.rows() == 3 && !list.scrolls());
    auto window = list.window();
    CHECK(window.width == 453 && window.height == 220);
    CHECK(window.x == 201 && window.y == 130);
    CHECK(list.rowY(0) == 170 && list.rowY(2) == 310);
    CHECK(list.rowX() == 399);
    CHECK(list.bar().empty());
    CHECK(list.indexAt(0, 399, 140) == 0);
    CHECK(list.indexAt(0, 399, 300) == 2);
    CHECK(list.indexAt(0, 399, 345) == -1);
    CHECK(list.spot(0, 399, 136) == ListSpot::Row);
    CHECK(list.spot(0, 399, 340) == ListSpot::Row);
    CHECK(list.spot(0, 620, 240) == ListSpot::Window);
    CHECK(list.spot(0, 100, 240) == ListSpot::Outside);
}

static void longList()
{
    // Forty options: five rows showing, the bar's 330 px track right of them.
    DropdownGeometry list(40);
    CHECK(list.rows() == 5 && list.scrolls() && list.maxTop() == 35);
    auto rows = list.rowsBox();
    CHECK(rows.y == 65 && rows.height == 350);
    CHECK(list.window().height == 360);
    auto bar = list.bar();
    CHECK(bar.x == 592 && bar.y == 75 && bar.height == 330);
    CHECK(list.indexAt(10, 399, 65) == 10);
    CHECK(list.indexAt(10, 399, 414) == 14);
    CHECK(list.indexAt(99, 399, 414) == 39);

    // The edges are the rows' first and last 22 px, only while it can scroll that way.
    CHECK(list.spot(0, 399, 70) == ListSpot::Row);
    CHECK(list.spot(1, 399, 70) == ListSpot::EdgeTop);
    CHECK(list.spot(1, 399, 87) == ListSpot::Row);
    CHECK(list.spot(0, 399, 400) == ListSpot::EdgeBottom);
    CHECK(list.spot(35, 399, 400) == ListSpot::Row);
    CHECK(list.spot(0, 600, 240) == ListSpot::Bar);

    // The thumb runs the track's length less its own, and dragging it back gives the same row.
    CHECK(list.thumbY(0) == 103);
    CHECK(list.thumbY(35) == 377);
    CHECK(list.topForThumb(103) == 0);
    CHECK(list.topForThumb(377) == 35);
    CHECK(list.topForThumb(240) == 18);
    CHECK(list.topForThumb(0) == 0 && list.topForThumb(480) == 35);

    // Keeping an option in view moves the list as little as it takes.
    CHECK(list.topShowing(12, 10) == 10);
    CHECK(list.topShowing(16, 10) == 12);
    CHECK(list.topShowing(3, 10) == 3);
    CHECK(list.topShowing(39, 0) == 35);
}

static void cursor()
{
    // A group label and a disabled option can't be picked.
    std::vector<bool> pickable { false, true, false, true, true };
    CHECK(firstCursor(pickable, -1) == 1);
    CHECK(firstCursor(pickable, 3) == 3);
    CHECK(firstCursor(pickable, 2) == 1);
    CHECK(nextPickable(pickable, 1, 1) == 3);
    CHECK(nextPickable(pickable, 3, -1) == 1);
    CHECK(nextPickable(pickable, 1, -1) == 1);
    CHECK(nextPickable(pickable, 4, 1) == 4);
    CHECK(firstCursor({ false, false }, -1) == -1);
}

static void edges()
{
    EdgeScroll edge;
    // A quick tap on an edge scrolls nothing.
    CHECK(edge.step(ListSpot::EdgeBottom, 1000) == 0);
    CHECK(edge.step(ListSpot::EdgeBottom, 1200) == 0);
    CHECK(!edge.scrolled());
    // Resting there, a row after 300 ms, then one every 150 ms.
    CHECK(edge.step(ListSpot::EdgeBottom, 1300) == 1);
    CHECK(edge.scrolled());
    CHECK(edge.step(ListSpot::EdgeBottom, 1400) == 0);
    CHECK(edge.step(ListSpot::EdgeBottom, 1450) == 1);
    CHECK(edge.step(ListSpot::EdgeBottom, 1600) == 1);
    // Moving to the other edge starts over.
    CHECK(edge.step(ListSpot::EdgeTop, 1700) == 0);
    CHECK(edge.step(ListSpot::EdgeTop, 2000) == -1);
    // Off the edges it stops.
    CHECK(edge.step(ListSpot::Row, 2100) == 0);
    CHECK(edge.step(ListSpot::Row, 3000) == 0);
    edge.stop();
    CHECK(!edge.scrolled());
}

int main()
{
    shortList();
    longList();
    cursor();
    edges();
    if (failures) {
        std::printf("dropdown-test: %d failed\n", failures);
        return 1;
    }
    std::printf("dropdown-test: ok\n");
    return 0;
}
