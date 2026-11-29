// Mac check of the bookmark book's touch areas against what the book draws. It poses the real BookmarkScreen and asks
// hit() about the pixels of the page arrows, the slots and the book's edges, with the pages full and empty, a bookmark
// carried and a leaf turning.
//   book-touch-check

#include "StockMessages.h"

#include "BookCover.h"
#include "BookPageL.h"
#include "BookmarkPanel_01.h"
#include "BookmarkScreen.h"

#include <cstdio>

using namespace BiscottiWeb;
namespace P = browser_ui::BookmarkPanel_01;
namespace C = browser_ui::BookCover;
namespace G = browser_ui::BookPageL;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

constexpr float kRootX = 427;
constexpr float kRootY = 240;
constexpr double kOpened = 5000;

// A book with the first slots filled, open and at rest on a spread.
static BookState bookWith(int used, int spread)
{
    BookState state;
    state.open = true;
    state.owner = "Mika";
    state.spread = spread;
    state.slots.assign(80, { });
    for (int slot = 0; slot < used; ++slot) {
        state.slots[slot].used = true;
        state.slots[slot].title = "Bookmark";
    }
    return state;
}

static void open(BookmarkScreen& screen, const BookState& state)
{
    screen.pose(state, 0);
    screen.pose(state, kOpened);
}

// Where the book draws a page's arrow, from the layout alone: the page for leaf is a child of the cover.
static PaneRect arrowOf(int leafPane)
{
    Scene panel(P::kLayout);
    panel.animate(P::Anim_In, 20);
    Scene* cover = panel.part(P::L_BookCover);
    cover->animate(C::Anim_In, 20);
    PanePoint coverAt = panel.origin(P::L_BookCover, kRootX, kRootY);
    Scene* page = cover->part(leafPane);
    return page->paneRect(G::P_BtnSlide, cover->origin(leafPane, coverAt.x, coverAt.y));
}

// How many pixels of the rect answer with item.
static int pixelsWith(const BookmarkScreen& screen, const PaneRect& rect, BookItem item)
{
    int count = 0;
    for (int y = rect.y; y < rect.y + rect.height; ++y) {
        for (int x = rect.x; x < rect.x + rect.width; ++x) {
            int slot = 0;
            if (screen.hit(x, y, slot) == item)
                ++count;
        }
    }
    return count;
}

// The stock touch area starts a few pixels inside the drawn disc, so most of it is what a tap has to land on, not all.
static bool mostly(const BookmarkScreen& screen, const PaneRect& rect, BookItem item)
{
    return pixelsWith(screen, rect, item) * 100 >= rect.width * rect.height * 85;
}

int main()
{
    if (!loadStockMessages())
        return 0;
    int slot = 0;

    // The first spread with five bookmarks and the right page empty, the way the book first opens: the whole of the
    // right arrow turns forward, not just the strip of it past the empty slots' frames.
    {
        BookmarkScreen screen;
        open(screen, bookWith(5, 0));
        PaneRect arrow = arrowOf(C::L_PageR_01);
        CHECK(arrow.width > 0 && arrow.height > 0);
        CHECK(mostly(screen, arrow, BookItem::TurnForward));
        // The left page has nothing before it, so its arrow takes nothing.
        CHECK(screen.hit(30, 233, slot) == BookItem::None);
        // An empty slot still answers away from the arrow and the edge.
        CHECK(screen.hit(500, 133, slot) == BookItem::Blank && slot == 5);
        // The bookmarks' rows and their edit buttons.
        CHECK(screen.hit(200, 110, slot) == BookItem::Bookmark && slot == 0);
        CHECK(screen.hit(360, 110, slot) == BookItem::Edit && slot == 0);
        CHECK(screen.hit(200, 360, slot) == BookItem::Bookmark && slot == 4);
    }

    // Both pages empty on a middle spread: each arrow turns over all of its drawn size.
    {
        BookmarkScreen screen;
        open(screen, bookWith(0, 3));
        PaneRect right = arrowOf(C::L_PageR_04);
        PaneRect left = arrowOf(C::L_PageL_03);
        CHECK(mostly(screen, right, BookItem::TurnForward));
        CHECK(mostly(screen, left, BookItem::TurnBack));
    }

    // Full pages, as before.
    {
        BookmarkScreen screen;
        open(screen, bookWith(80, 3));
        PaneRect right = arrowOf(C::L_PageR_04);
        PaneRect left = arrowOf(C::L_PageL_03);
        CHECK(mostly(screen, right, BookItem::TurnForward));
        CHECK(mostly(screen, left, BookItem::TurnBack));
    }

    // The last spread has nothing to turn to forward, and the first nothing back.
    {
        BookmarkScreen screen;
        open(screen, bookWith(0, 7));
        PaneRect right = arrowOf(C::L_PageR_08);
        CHECK(pixelsWith(screen, right, BookItem::TurnForward) == 0);
        CHECK(screen.hit(840, 233, slot) == BookItem::None);
    }

    // A bookmark carried to an empty slot still lands in it, and the arrow beside it still takes the tab.
    {
        BookmarkScreen screen;
        BookState state = bookWith(5, 0);
        state.lifted = 2;
        open(screen, state);
        PaneRect arrow = arrowOf(C::L_PageR_01);
        CHECK(mostly(screen, arrow, BookItem::TurnForward));
        CHECK(screen.hit(500, 133, slot) == BookItem::Blank && slot == 5);
        CHECK(screen.hit(200, 233, slot) == BookItem::Blank && slot == 2);
    }

    // While a leaf turns the rows take nothing, the book's edges still turn, and the rows come back after.
    {
        BookmarkScreen screen;
        BookState state = bookWith(5, 0);
        open(screen, state);
        state.spread = 1;
        screen.pose(state, kOpened + 100);
        screen.pose(state, kOpened + 300);
        CHECK(screen.animating());
        CHECK(screen.hit(200, 110, slot) == BookItem::None);
        CHECK(screen.hit(830, 233, slot) == BookItem::TurnForward);
        CHECK(screen.hit(20, 233, slot) == BookItem::TurnBack);
        screen.pose(state, kOpened + 1200);
        CHECK(!screen.animating());
        CHECK(screen.hit(830, 233, slot) == BookItem::TurnForward);
        CHECK(screen.hit(20, 233, slot) == BookItem::TurnBack);
    }

    if (failures) {
        std::printf("book-touch-check: %d failed\n", failures);
        return 1;
    }
    std::printf("book-touch-check: ok\n");
    return 0;
}
