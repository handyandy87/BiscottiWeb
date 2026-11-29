// Mac checks of SuspendedBalloon.h: the line's text, the balloon's width and how long it stays up.
#include "StockMessages.h"

#include "../src/SuspendedBalloon.h"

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
    if (!loadStockMessages())
        return 0;
    CHECK(balloonText("Mario Kart 8") == stockText("ToolBar_Balloon_SearchGameTitle", { "Mario Kart 8" }));
    CHECK(balloonText("").empty());
    CHECK(balloonText("  \n\t ").empty());
    // Line breaks and tabs in a title's name become single spaces, the ends are trimmed.
    CHECK(balloonName("  The Legend of Zelda:\n\tBreath of the Wild \n") == "The Legend of Zelda: Breath of the Wild");
    CHECK(balloonName("a\x01" "b") == "a b");
    // A long name is cut at a character, not in the middle of one.
    std::string long_name(kBalloonNameMax - 1, 'a');
    long_name += "\xc3\xa9";
    long_name += "tail";
    std::string cut = balloonName(long_name);
    CHECK(cut.size() == kBalloonNameMax - 1);
    CHECK(cut.find('\xc3') == std::string::npos);
    CHECK(balloonName(std::string(500, 'b')).size() == kBalloonNameMax);

    // The balloon is as wide as its text needs, between the short pose and the layout's width.
    CHECK(balloonWidth(10) == kBalloonMinWidth);
    CHECK(balloonWidth(200) == 256);
    CHECK(balloonWidth(1000) == kBalloonMaxWidth);
    CHECK(kBalloonRight <= 854);

    // It stays up for kBalloonShownMs from when it came, and a clock before that doesn't show it.
    CHECK(balloonUp(1000, 1000));
    CHECK(balloonUp(1000 + kBalloonShownMs - 1, 1000));
    CHECK(!balloonUp(1000 + kBalloonShownMs, 1000));
    CHECK(!balloonUp(500, 1000));
    CHECK(!balloonUp(1000, -1));

    if (failures)
        std::printf("%d failed\n", failures);
    else
        std::printf("suspended-balloon-test: all passed\n");
    return failures ? 1 : 0;
}
