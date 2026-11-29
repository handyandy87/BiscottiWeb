#include "PowerDown.h"

#include <cstdio>

using namespace BiscottiWeb;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

int main()
{
    ApdVideoKeeper keeper(10000);
    CHECK(keeper.step(false, 0) == ApdVideoKeeper::Step::None);
    CHECK(keeper.step(true, 100) == ApdVideoKeeper::Step::Start);
    CHECK(keeper.step(true, 5000) == ApdVideoKeeper::Step::None);
    CHECK(keeper.step(true, 10100) == ApdVideoKeeper::Step::Again);
    CHECK(keeper.step(true, 12000) == ApdVideoKeeper::Step::None);
    CHECK(keeper.step(false, 12100) == ApdVideoKeeper::Step::Stop);
    CHECK(keeper.step(false, 12200) == ApdVideoKeeper::Step::None);
    CHECK(keeper.step(true, 13000) == ApdVideoKeeper::Step::Start);

    CHECK(!ApdVideoKeeper::holds(false, false));
    CHECK(ApdVideoKeeper::holds(true, false));
    CHECK(ApdVideoKeeper::holds(false, true));

    ApdNoticeTimer notice(20, 60);
    CHECK(!notice.visible(0));
    CHECK(!notice.update(true, 300, 0));
    CHECK(!notice.update(false, 30, 0));
    CHECK(!notice.update(true, 0, 0));
    CHECK(notice.update(true, 60, 1000));
    CHECK(notice.visible(1000) && notice.wanted());
    CHECK(notice.frame(1000) == 0);
    CHECK(notice.frame(1000 + 1000.0 / 6) == 10 || notice.frame(1000 + 1000.0 / 6) > 9.9);
    CHECK(notice.frame(5000) == 20);
    CHECK(notice.visible(5000) && !notice.animating(5000));
    CHECK(!notice.update(true, 20, 6000));
    CHECK(notice.update(true, 120, 7000));
    CHECK(!notice.wanted() && notice.fadingOut(7100) && notice.visible(7100));
    CHECK(!notice.visible(7000 + 400));
    CHECK(notice.update(true, 10, 9000));
    CHECK(notice.update(false, 10, 9500));
    CHECK(!notice.wanted());
    printf(failures ? "power-down-test: %d failed\n" : "power-down-test: all passed\n", failures);
    return failures != 0;
}
