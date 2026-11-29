// Mac checks of CopyPaste.h: which keyboards show Copy and Paste.
#include "../src/CopyPaste.h"

#include <cstdio>
#include <initializer_list>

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
    CHECK(keyboardCopyPaste(true, KeyboardUse::Address));
    CHECK(keyboardCopyPaste(true, KeyboardUse::Text));
    CHECK(!keyboardCopyPaste(true, KeyboardUse::Secret));
    CHECK(!keyboardCopyPaste(true, KeyboardUse::Number));
    for (KeyboardUse use : { KeyboardUse::Address, KeyboardUse::Text, KeyboardUse::Secret, KeyboardUse::Number })
        CHECK(!keyboardCopyPaste(false, use));
    if (!failures)
        std::printf("copy-paste-test: ok\n");
    return failures ? 1 : 0;
}
