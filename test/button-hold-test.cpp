// Mac checks of ButtonHold.h: a tap acts on the lift, a hold acts once at the hold time.
#include "../src/ButtonHold.h"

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
    ButtonHold hold;
    // A quick tap: nothing fires, and the lift is a tap.
    hold.press(1000);
    CHECK(!hold.fire(1100));
    CHECK(!hold.fire(1499));
    CHECK(hold.release() == ButtonHold::Lift::Tap);

    // Held: fires once at 500 ms, never again, and the lift is no tap.
    hold.press(2000);
    CHECK(!hold.fire(2499));
    CHECK(hold.fire(2500));
    CHECK(!hold.fire(2600));
    CHECK(hold.release() == ButtonHold::Lift::Nothing);
    CHECK(!hold.fire(9000));

    // A lift with no press behind it, like one that came in while a dialog had the input, is nothing.
    CHECK(hold.release() == ButtonHold::Lift::Nothing);
    hold.press(3000);
    hold.cancel();
    CHECK(!hold.fire(4000) && hold.release() == ButtonHold::Lift::Nothing);

    // A press that comes right after a hold starts over.
    hold.press(5000);
    CHECK(hold.fire(5600));
    hold.release();
    hold.press(6000);
    CHECK(!hold.fire(6100) && hold.release() == ButtonHold::Lift::Tap);

    if (failures) {
        std::printf("button-hold-test: %d failed\n", failures);
        return 1;
    }
    std::printf("button-hold-test: ok\n");
    return 0;
}
