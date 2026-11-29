// Mac checks of WindowClose.h with TabRules.h: what a page's window.close() leaves behind.
#include "../src/TabRules.h"
#include "../src/WindowClose.h"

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
    WindowCloseQueue queue;
    CHECK(queue.empty() && queue.take().empty());
    // Nothing closes until the loop takes the queue, and it holds each tab once.
    CHECK(queue.request(3));
    CHECK(queue.request(5));
    CHECK(!queue.request(3));
    CHECK(!queue.empty());
    auto taken = queue.take();
    CHECK(taken.size() == 2 && taken[0] == 3 && taken[1] == 5);
    CHECK(queue.empty());
    // A request that comes while the loop closes the others waits for the next pass.
    queue.request(7);
    CHECK(queue.take().size() == 1 && queue.take().empty());

    // The close itself goes by the tab's X: two tabs close, the only tab goes to the start page,
    // the only tab on the start page stays, and with the lone X off the only tab stays too.
    CHECK(tabClose(2, true, false) == TabClose::Close);
    CHECK(tabClose(2, false, true) == TabClose::Close);
    CHECK(tabClose(1, true, false) == TabClose::StartPage);
    CHECK(tabClose(1, true, true) == TabClose::Stays);
    CHECK(tabClose(1, false, false) == TabClose::None);
    if (failures) {
        std::printf("window-close-test: %d failed\n", failures);
        return 1;
    }
    std::printf("window-close-test: all passed\n");
    return 0;
}
