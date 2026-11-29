// Mac checks of ParentalGate.h: when a restricted console asks, blocks or lets the browser start, and
// the three tries.
#include "../src/ParentalGate.h"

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
    CHECK(launchGate(true, false, true) == LaunchGate::Open);
    CHECK(launchGate(true, false, false) == LaunchGate::Open);
    CHECK(launchGate(true, true, true) == LaunchGate::AskPin);
    CHECK(launchGate(true, true, false) == LaunchGate::Blocked);
    // Switched off, a restriction does nothing.
    CHECK(launchGate(false, true, true) == LaunchGate::Open);
    CHECK(launchGate(false, true, false) == LaunchGate::Open);

    PinTries tries;
    // Before start() nothing is let through.
    CHECK(tries.attempt(true) == PinTries::Result::Locked);
    tries.start();
    CHECK(tries.attempt(false) == PinTries::Result::Again && tries.left() == 2);
    CHECK(tries.attempt(false) == PinTries::Result::Again && tries.left() == 1);
    CHECK(tries.attempt(false) == PinTries::Result::Locked && tries.left() == 0);
    // Locked stays locked, even for the right PIN.
    CHECK(tries.attempt(true) == PinTries::Result::Locked);
    // The right one on the last try gets in.
    tries.start();
    CHECK(tries.attempt(false) == PinTries::Result::Again);
    CHECK(tries.attempt(false) == PinTries::Result::Again);
    CHECK(tries.attempt(true) == PinTries::Result::Accepted);

    // arm() starts once, so asking again after a wrong PIN doesn't bring the tries back.
    PinTries once;
    once.arm();
    CHECK(once.attempt(false) == PinTries::Result::Again);
    once.arm();
    CHECK(once.left() == 2);
    CHECK(once.attempt(false) == PinTries::Result::Again);
    CHECK(once.attempt(false) == PinTries::Result::Locked);
    once.arm();
    CHECK(once.attempt(true) == PinTries::Result::Locked);

    if (failures) {
        std::printf("parental-gate-test: %d failed\n", failures);
        return 1;
    }
    std::printf("parental-gate-test: ok\n");
    return 0;
}
