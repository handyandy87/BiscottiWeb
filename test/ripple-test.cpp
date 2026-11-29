// Mac checks of RippleTimer.h: how long a ripple plays, how many play at once, and where.
#include "../src/RippleTimer.h"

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
    RippleTimer timer(25);
    CHECK(!timer.active(0));
    timer.tap({ 100, 80, true, 300, 200, 1000 });
    CHECK(timer.active(1000));
    CHECK(RippleTimer::frameAt(timer.live()[0], 1000) == 0);
    // 25 frames of 60 a second is 416.7 ms.
    CHECK(timer.active(1000 + 400));
    CHECK(!timer.active(1000 + 417));
    CHECK(timer.live().empty());

    // Overlapping taps each have their own clock, and the oldest goes after four.
    for (int index = 0; index < 5; ++index)
        timer.tap({ double(index), 0, false, 0, 0, 5000.0 + index * 50 });
    CHECK(timer.live().size() == RippleTimer::kMost);
    CHECK(timer.live()[0].padX == 1);
    CHECK(RippleTimer::frameAt(timer.live()[3], 5400) < RippleTimer::frameAt(timer.live()[0], 5400));
    // Each ends on its own time.
    CHECK(timer.active(5000 + 50 * 1 + 417));
    CHECK(timer.live().size() == 3);
    CHECK(!timer.active(6000));

    if (failures) {
        std::printf("ripple-test: %d failed\n", failures);
        return 1;
    }
    std::printf("ripple-test: ok\n");
    return 0;
}
