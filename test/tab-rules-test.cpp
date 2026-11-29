// Mac checks of TabRules.h: when a tab has an X and what closing it does.
#include "../src/TabRules.h"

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
    CHECK(tabClose(2, false, false) == TabClose::Close);
    CHECK(tabClose(6, true, true) == TabClose::Close);
    CHECK(tabClose(1, true, false) == TabClose::StartPage);
    // Already on the start page, the only tab's X shows and has nothing to go back to.
    CHECK(tabClose(1, true, true) == TabClose::Stays);
    // Switched off, the only tab can't be closed, as before.
    CHECK(tabClose(1, false, false) == TabClose::None);
    CHECK(tabClose(0, true, false) == TabClose::None);
    if (failures) {
        std::printf("tab-rules-test: %d failed\n", failures);
        return 1;
    }
    std::printf("tab-rules-test: all passed\n");
    return 0;
}
