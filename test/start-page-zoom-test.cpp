// Mac checks of StartPageZoom.h: which pages can't zoom, and how often an ignored input logs.
#include "../src/StartPageZoom.h"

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

static void locking()
{
    StartPageZoom off;
    CHECK(!off.allowed());
    CHECK(off.locked(true));
    CHECK(!off.locked(false));
    StartPageZoom on(true);
    CHECK(on.allowed());
    CHECK(!on.locked(true));
    CHECK(!on.locked(false));
}

// A tab's address decides it each time, so a tab that leaves the start page zooms and one that
// comes back doesn't.
static void followsThePage()
{
    StartPageZoom zoom;
    bool onStart = true;
    CHECK(zoom.locked(onStart));
    onStart = false;
    CHECK(!zoom.locked(onStart));
    onStart = true;
    CHECK(zoom.locked(onStart));
}

static void logging()
{
    StartPageZoom zoom;
    CHECK(zoom.shouldLog(5000));
    CHECK(!zoom.shouldLog(5100));
    CHECK(!zoom.shouldLog(6999));
    CHECK(zoom.shouldLog(7000));
    CHECK(!zoom.shouldLog(7001));
}

int main()
{
    locking();
    followsThePage();
    logging();
    if (failures)
        return 1;
    std::printf("start-page-zoom-test: ok\n");
    return 0;
}
