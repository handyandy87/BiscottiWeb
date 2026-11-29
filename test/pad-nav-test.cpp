// Mac checks of PadNav.h and the History cursor helpers in HistoryModel.h.
#include "../src/HistoryModel.h"
#include "../src/PadNav.h"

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

static void topBar()
{
    // A corner button's pane as the layout has it: 300 wide and 130 tall, 98 above the screen to its 32nd row.
    constexpr int kBarHeight = 32;
    CHECK(!topBarButtonHit(0, -98, 300, 130, kBarHeight, 100, 40));
    CHECK(topBarButtonHit(0, -98, 300, 130, kTopBarTouchHeight, 100, 40));
    CHECK(topBarButtonHit(0, -98, 300, 130, kTopBarTouchHeight, 100, kTopBarTouchHeight - 1));
    CHECK(!topBarButtonHit(0, -98, 300, 130, kTopBarTouchHeight, 100, kTopBarTouchHeight));
    CHECK(topBarButtonHit(0, -98, 300, 130, kTopBarTouchHeight, 100, 0));
    CHECK(topBarButtonHit(0, -98, 300, 130, kBarHeight, 100, 31));
    CHECK(!topBarButtonHit(0, -98, 300, 130, kTopBarTouchHeight, 300, 10));
    CHECK(!topBarButtonHit(0, -98, 300, 130, kTopBarTouchHeight, -1, 10));
    // The field and the page info button stay their own height.
    CHECK(topBarButtonHit(0, 0, 42, 32, kBarHeight, 10, 31));
    CHECK(!topBarButtonHit(0, 0, 42, 32, kBarHeight, 10, 32));
    CHECK(!topBarButtonHit(0, 0, 42, 32, kBarHeight, 10, 40));
    CHECK(kTopBarTouchHeight >= 44 && kTopBarTouchHeight <= 48);
}

static void sticks()
{
    CHECK(stickPixels(0.1, 1, kListStickSpeed) == 0);
    CHECK(stickPixels(-0.2, 1, kListStickSpeed) == 0);
    CHECK(stickPixels(1, 1, 9) == 9);
    CHECK(stickPixels(-1, 2, 9) == -18);
    CHECK(stickPixels(1.5, 1, 9) == 9);
    double half = stickPixels(0.6, 1, 9);
    CHECK(half > 0 && half < 9);
    // Pushed down, the list moves up the way the page does, and it stops at both ends.
    CHECK(stickScrolled(100, -1, 1, 500) == 109);
    CHECK(stickScrolled(100, 1, 1, 500) == 91);
    CHECK(stickScrolled(3, 1, 1, 500) == 0);
    CHECK(stickScrolled(496, -1, 1, 500) == 500);
    CHECK(stickScrolled(0, -1, 1, 0) == 0);
    CHECK(stickScrolled(100, 0.1, 5, 500) == 100);
}

static void scrolling()
{
    // The view is 100 to 468.
    CHECK(scrollToShow(200, 70, 100, 468, 50, 800) == 50);
    CHECK(scrollToShow(90, 70, 100, 468, 50, 800) == 40);
    CHECK(scrollToShow(90, 70, 100, 468, 5, 800) == 0);
    CHECK(scrollToShow(440, 70, 100, 468, 50, 800) == 92);
    CHECK(scrollToShow(440, 70, 100, 468, 790, 800) == 800);
    CHECK(itemShown(200, 70, 100, 468));
    CHECK(itemShown(75, 70, 100, 468));
    CHECK(!itemShown(60, 70, 100, 468));
    CHECK(itemShown(432, 70, 100, 468));
    CHECK(!itemShown(433, 70, 100, 468));
    CHECK(!itemShown(440, 70, 100, 468));
}

static void cursor()
{
    // Five items, the middle three on screen.
    std::vector<bool> shown { false, true, true, true, false };
    CHECK(cursorStep(shown, -1, 1) == 1);
    CHECK(cursorStep(shown, -1, -1) == 1);
    CHECK(cursorStep(shown, 2, 1) == 3);
    CHECK(cursorStep(shown, 2, -1) == 1);
    // At the end of what shows it goes on to the item past it, which the list then scrolls to.
    CHECK(cursorStep(shown, 3, 1) == 4);
    // A cursor that was scrolled off lands on the first item showing instead of stepping.
    CHECK(cursorStep(shown, 0, 1) == 1);
    CHECK(cursorStep(shown, 4, -1) == 1);
    CHECK(cursorStep(shown, 4, 1) == 1);
    CHECK(cursorStep({ false, false }, -1, 1) == -1);
    CHECK(cursorStep({}, -1, 1) == -1);
    std::vector<bool> all { true, true };
    CHECK(cursorStep(all, 1, 1) == 1);
    CHECK(cursorStep(all, 0, -1) == 0);
}

static void book()
{
    // Slots 0 to 4 on the left page, 5 to 9 on the right. Left: rows 0, 1 and 3 hold a bookmark. Right: rows 1 and 4.
    std::vector<bool> used(kBookSlotsShown, false);
    for (int slot : { 0, 1, 3, 6, 9 })
        used[slot] = true;
    CHECK(bookCursorStep(used, -1, 0, 1) == 0);
    CHECK(bookCursorStep(used, -1, 1, 0) == 0);
    CHECK(bookCursorStep(used, 0, 0, 1) == 1);
    CHECK(bookCursorStep(used, 1, 0, 1) == 3);
    CHECK(bookCursorStep(used, 3, 0, 1) == 3);
    CHECK(bookCursorStep(used, 3, 0, -1) == 1);
    CHECK(bookCursorStep(used, 0, 0, -1) == 0);
    // Across to the right page: the same row when it's used, else the nearest row that is.
    CHECK(bookCursorStep(used, 1, 1, 0) == 6);
    CHECK(bookCursorStep(used, 0, 1, 0) == 6);
    CHECK(bookCursorStep(used, 3, 1, 0) == 9);
    CHECK(bookCursorStep(used, 6, -1, 0) == 1);
    CHECK(bookCursorStep(used, 9, -1, 0) == 3);
    CHECK(bookCursorStep(used, 6, 1, 0) == 6);
    CHECK(bookCursorStep(used, 1, -1, 0) == 1);
    // A cursor on a slot that's empty now, or none used at all.
    CHECK(bookCursorStep(used, 2, 0, 1) == 0);
    CHECK(bookCursorStep(std::vector<bool>(kBookSlotsShown, false), 0, 0, 1) == -1);
    std::vector<bool> leftOnly(kBookSlotsShown, false);
    leftOnly[2] = true;
    CHECK(bookCursorStep(leftOnly, 2, 1, 0) == 2);
}

static void backs()
{
    ProxyFields kept { true, "proxy.example", "8080", false, "", "" };
    ProxyFields shown = kept;
    CHECK(!settingsBackAsks(shown, kept));
    shown.port = "8081";
    CHECK(settingsBackAsks(shown, kept));
    shown = kept;
    shown.use = false;
    CHECK(settingsBackAsks(shown, kept));
    shown = kept;
    shown.password = "x";
    CHECK(settingsBackAsks(shown, kept));
    CHECK(!settingsBackAsks({ }, { }));

    CHECK(manualBack(2, false, true, true) == ManualBack::Undo);
    CHECK(manualBack(2, true, true, true) == ManualBack::Undo);
    CHECK(manualBack(0, false, true, true) == ManualBack::Bounce);
    CHECK(manualBack(0, true, true, true) == ManualBack::Close);
    CHECK(manualBack(0, true, false, true) == ManualBack::Bounce);
    CHECK(manualBack(0, true, true, false) == ManualBack::Bounce);
}

static std::vector<HistoryRow> rows()
{
    // A heading, then 20 pages, a heading, 20 more.
    std::vector<HistoryRow> list;
    for (int day = 0; day < 2; ++day) {
        list.push_back({ true, -1, "Day", std::string() });
        for (int page = 0; page < 20; ++page)
            list.push_back({ false, day * 20 + page, "Page", "https://example.com/" + std::to_string(day * 20 + page) });
    }
    return list;
}

static void history()
{
    auto list = rows();
    auto layout = historyLayout(list);
    constexpr float kView = 380;
    // At the top the first page showing is the first page, row 1.
    CHECK(historyCursorShown(layout, list, -1, 0, kView) == 1);
    CHECK(historyCursorShown(layout, list, 3, 0, kView) == 3);
    // Scrolled far down, a cursor left at the top isn't on screen, and the press starts at the first row showing.
    float scroll = layout.top[30] - 10;
    CHECK(!historyRowShown(layout, list, 1, scroll, kView));
    int first = historyCursorShown(layout, list, 1, scroll, kView);
    CHECK(first >= 29 && first <= 31);
    CHECK(historyRowShown(layout, list, first, scroll, kView));
    CHECK(!list[first].heading);
    // A cursor on a row that's showing stays.
    CHECK(historyCursorShown(layout, list, 33, scroll, kView) == 33);
    // A heading at the top of the view is skipped for the page under it.
    float onHeading = layout.top[21] - 5;
    int under = historyCursorShown(layout, list, -1, onHeading, kView);
    CHECK(under == 22);
    CHECK(historyCursorShown(layout, list, 0, 0, kView) == 1);
    CHECK(!historyRowShown(layout, list, -1, 0, kView));
    CHECK(!historyRowShown(layout, list, 99, 0, kView));
    CHECK(historyCursorShown(layout, {}, -1, 0, kView) == -1);
}

int main()
{
    topBar();
    sticks();
    scrolling();
    cursor();
    book();
    backs();
    history();
    if (failures)
        std::printf("%d failed\n", failures);
    else
        std::printf("pad-nav-test: all passed\n");
    return failures ? 1 : 0;
}
