// Mac checks of FieldCaretModel.h: keeping the caret in view, the blink restarting on a move, and
// counting characters in UTF-8.
#include "../src/FieldCaretModel.h"

#include <cmath>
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

static bool near(double a, double b)
{
    return std::fabs(a - b) < 0.01;
}

int main()
{
    // A caret in view leaves the text where it is.
    CHECK(near(followCaret(0, 100, 300), 0));
    CHECK(near(followCaret(50, 100, 300), 50));
    // Typing past the right edge slides the text just far enough to show the bar.
    CHECK(near(followCaret(0, 400, 300), 103));
    CHECK(near(followCaret(0, 297, 300), 0));
    CHECK(near(followCaret(0, 298, 300), 1));
    // Moving back past the left edge puts the caret at it.
    CHECK(near(followCaret(200, 120, 300), 120));
    CHECK(near(followCaret(-5, 0, 300), 0));

    // The blink counts from the last move and wraps at the animation's 60 frames.
    CHECK(near(caretBlinkFrame(1000, 1000, 60), 0));
    CHECK(near(caretBlinkFrame(1500, 1000, 60), 30));
    CHECK(near(caretBlinkFrame(2500, 1000, 60), 30));
    CHECK(near(caretBlinkFrame(900, 1000, 60), 0));
    // One blink is a second at 60 frames, solid again at the start of each, and a move restarts it.
    CHECK(near(caretBlinkFrame(1999, 1000, 60), 59.94));
    CHECK(near(caretBlinkFrame(2000, 1000, 60), 0));
    CHECK(near(caretBlinkFrame(3250, 3000, 60), 15));

    // Characters, not bytes: two-byte and three-byte ones count once.
    std::string text = "a\xC3\xA9" "b\xE2\x82\xAC" "c";
    CHECK(utf8Prefix(text, 0) == 0);
    CHECK(utf8Prefix(text, 1) == 1);
    CHECK(utf8Prefix(text, 2) == 3);
    CHECK(utf8Prefix(text, 4) == 7);
    CHECK(utf8Prefix(text, 5) == text.size());
    CHECK(utf8Prefix(text, 99) == text.size());
    CHECK(utf8Prefix("", 3) == 0);

    if (failures)
        std::printf("%d failed\n", failures);
    else
        std::printf("field-caret-test: ok\n");
    return failures ? 1 : 0;
}
