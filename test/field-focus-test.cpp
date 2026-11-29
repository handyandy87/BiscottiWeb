// Mac checks of FieldFocus.h: what focus moving does to a field's keyboard, and where live text goes.
#include "../src/FieldFocus.h"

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
    // A tap on a field with no keyboard up brings one up.
    CHECK(focusMove(true, false, false, false, true) == FocusMove::Raise);
    // The same with no input to follow, or on a tab that isn't showing, leaves it alone.
    CHECK(focusMove(true, false, false, false, false) == FocusMove::Leave);
    CHECK(focusMove(false, false, false, false, true) == FocusMove::Leave);
    // Split code boxes: the page moves focus to the next box while the keyboard is up for the first.
    CHECK(focusMove(true, true, true, true, true) == FocusMove::Drop);
    CHECK(focusMove(true, true, true, true, false) == FocusMove::Drop);
    // Another tab's page moving focus doesn't touch this one's keyboard.
    CHECK(focusMove(false, true, false, true, true) == FocusMove::Leave);
    CHECK(focusMove(true, true, false, true, true) == FocusMove::Leave);
    // An address or search keyboard isn't a page field's.
    CHECK(focusMove(true, false, false, true, true) == FocusMove::Leave);

    CHECK(liveTarget(true, true, true, false) == LiveTarget::Push);
    // Focus is in a password field, or nowhere, so nothing is typed and the keyboard goes.
    CHECK(liveTarget(true, true, true, true) == LiveTarget::Drop);
    CHECK(liveTarget(true, true, false, false) == LiveTarget::Drop);
    // No field keyboard, or its page is gone: nothing to type into.
    CHECK(liveTarget(false, true, true, false) == LiveTarget::Skip);
    CHECK(liveTarget(true, false, true, false) == LiveTarget::Skip);

    if (failures) {
        std::printf("field-focus-test: %d failed\n", failures);
        return 1;
    }
    std::printf("field-focus-test: ok\n");
    return 0;
}
