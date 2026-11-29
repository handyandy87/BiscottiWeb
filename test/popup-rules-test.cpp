// Mac checks of PopupRules.h: which window requests open, and when the start page may reload.
#include "../src/PopupRules.h"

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
    // A tap on the page showing opens a tab while there's room.
    CHECK(windowVerdict(true, true, 1, 6) == WindowVerdict::Open);
    CHECK(windowVerdict(true, true, 5, 6) == WindowVerdict::Open);
    // A timer opens nothing, and neither does a hidden tab, with or without a gesture.
    CHECK(windowVerdict(false, true, 1, 6) == WindowVerdict::NoGesture);
    CHECK(windowVerdict(true, false, 1, 6) == WindowVerdict::AskerHidden);
    CHECK(windowVerdict(false, false, 1, 6) == WindowVerdict::AskerHidden);
    // The sixth tab is the last. A tap at the limit is turned down and says so.
    CHECK(windowVerdict(true, true, 6, 6) == WindowVerdict::TooMany);
    CHECK(windowNotice(WindowVerdict::TooMany));
    // A timer at the limit doesn't pop up a notice, and neither does a hidden tab.
    CHECK(windowVerdict(false, true, 6, 6) == WindowVerdict::NoGesture);
    CHECK(windowVerdict(true, false, 6, 6) == WindowVerdict::AskerHidden);
    CHECK(!windowNotice(WindowVerdict::NoGesture) && !windowNotice(WindowVerdict::AskerHidden) && !windowNotice(WindowVerdict::Open));

    // The reload waits for the finger, whatever's up, and two quiet seconds.
    CHECK(startReloadReady(5000, -1, false, false));
    CHECK(!startReloadReady(5000, 4000, true, false));
    CHECK(!startReloadReady(5000, 4000, false, false));
    CHECK(!startReloadReady(5000, 3001, false, false));
    CHECK(startReloadReady(5000, 3000, false, false));
    CHECK(!startReloadReady(9000, 1000, false, true));
    CHECK(startReloadReady(9000, 1000, false, false));
    CHECK(startReloadReady(5000, 4000, false, false, 500));
    CHECK(!startReloadReady(5000, 4600, false, false, 500));

    if (failures)
        return 1;
    std::printf("popup rules ok\n");
    return 0;
}
