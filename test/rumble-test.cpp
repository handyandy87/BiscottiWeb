// Mac checks of Rumble.h: the patterns, and when the gate lets one through.
#include "../src/Rumble.h"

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
    auto press = rumblePattern(RumbleKind::Press);
    auto error = rumblePattern(RumbleKind::Error);
    CHECK(press.length == 1 && press.steps[0] == 0xff);
    CHECK(error.length == 4 && error.steps[0] == 0xff && error.steps[1] == 0 && error.steps[2] == 0xff);
    CHECK(error.length <= sizeof(error.steps) && press.length <= sizeof(press.steps));

    RumbleGate gate;
    CHECK(!gate.allow(false, RumbleKind::Press, 1000, false));
    CHECK(gate.allow(true, RumbleKind::Press, 1000, false));
    // A second press inside the gap is the same one, and one after it is a new one.
    CHECK(!gate.allow(true, RumbleKind::Press, 1100, false));
    CHECK(gate.allow(true, RumbleKind::Press, 1150, false));
    // An error right after a press still goes, but a second error doesn't.
    CHECK(gate.allow(true, RumbleKind::Error, 1200, false));
    CHECK(!gate.allow(true, RumbleKind::Error, 1250, false));
    CHECK(!gate.allow(true, RumbleKind::Press, 1300, false));
    // Never with media playing, and that doesn't use up the gap.
    CHECK(!gate.allow(true, RumbleKind::Press, 5000, true));
    CHECK(!gate.allow(true, RumbleKind::Error, 5001, true));
    CHECK(gate.allow(true, RumbleKind::Press, 5002, false));

    if (!failures)
        std::printf("rumble-test: ok\n");
    return failures ? 1 : 0;
}
