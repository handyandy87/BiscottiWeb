// Mac checks of DialogKinds.h: where DFormat's and DSelectEngine's boxes go and how the engine pick
// moves.
#include "StockMessages.h"

#include "../src/DialogKinds.h"

#include <algorithm>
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

static bool inside(const FormBox& inner, const FormBox& outer)
{
    return inner.x >= outer.x && inner.y >= outer.y && inner.x + inner.width <= outer.x + outer.width && inner.y + inner.height <= outer.y + outer.height;
}

static bool overlaps(const FormBox& a, const FormBox& b)
{
    return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
}

int main()
{
    if (!loadStockMessages())
        return 0;
    // DFormat: the blue button is over the dark one, both under the text, all inside the 854x480 screen.
    // The text's box runs a few pixels under the blue button's bounds, as the layout's does.
    CHECK(kResetText.y + kResetText.height / 2 < kResetWarningFace.y);
    CHECK(kResetWarningFace.y + kResetWarningFace.height <= kResetCancelFace.y);
    CHECK(kResetCancelFace.y + kResetCancelFace.height <= 480);
    CHECK(!overlaps(kResetWarningTouch, kResetCancelTouch));
    CHECK(inside(kResetWarningFace, kResetWarningTouch) || overlaps(kResetWarningFace, kResetWarningTouch));
    CHECK(resetTouch(kResetReset).y == kResetWarningTouch.y);
    CHECK(resetTouch(kResetCancel).y == kResetCancelTouch.y);
    CHECK(kResetCancel == 0 && kResetReset == 1);

    // DSelectEngine: the logos sit side by side in the same row and don't touch.
    CHECK(engineWindow(kEngineGoogle).x < engineWindow(kEngineYahoo).x);
    CHECK(engineWindow(kEngineGoogle).y == engineWindow(kEngineYahoo).y);
    // The windows' margins overlap; the bounds that take a touch don't.
    CHECK(!overlaps(engineTouch(kEngineGoogle), engineTouch(kEngineYahoo)));
    CHECK(inside(engineTouch(kEngineGoogle), engineWindow(kEngineGoogle)));
    CHECK(inside(engineTouch(kEngineYahoo), engineWindow(kEngineYahoo)));
    CHECK(kEngineText.y + kEngineText.height <= engineWindow(0).y + 20);

    // The middle of each logo is that logo, the gap and the text aren't.
    FormBox google = engineTouch(kEngineGoogle);
    FormBox yahoo = engineTouch(kEngineYahoo);
    CHECK(engineChoiceAt(google.x + google.width / 2, google.y + google.height / 2) == kEngineGoogle);
    CHECK(engineChoiceAt(yahoo.x + yahoo.width / 2, yahoo.y + yahoo.height / 2) == kEngineYahoo);
    CHECK(engineChoiceAt(427, 230) == -1);
    CHECK(engineChoiceAt(427, 80) == -1);
    CHECK(engineChoiceAt(google.x - 1, google.y + 10) == -1);

    // Left and Right move the check, both or neither leave it.
    CHECK(moveEngineChoice(kEngineGoogle, false, true) == kEngineYahoo);
    CHECK(moveEngineChoice(kEngineYahoo, true, false) == kEngineGoogle);
    CHECK(moveEngineChoice(kEngineYahoo, false, true) == kEngineYahoo);
    CHECK(moveEngineChoice(kEngineGoogle, true, true) == kEngineGoogle);
    CHECK(moveEngineChoice(kEngineYahoo, false, false) == kEngineYahoo);

    // The forms carry their kind and start on the engine the browser has.
    CHECK(resetForm().kind == DialogKind::Reset);
    CHECK(!resetForm().active());
    CHECK(engineForm(0).kind == DialogKind::Engine && engineForm(0).choice == kEngineGoogle);
    CHECK(engineForm(1).choice == kEngineYahoo);
    CHECK(engineForm(7).choice == kEngineYahoo);
    CHECK(engineForm(0) != engineForm(1));
    CHECK(DialogForm().kind == DialogKind::Plain);
    // alert("") still puts a dialog up.
    CHECK(!pageDialogText("").empty());
    CHECK(pageDialogText("").find_first_not_of(" \n") == std::string::npos);
    CHECK(pageDialogText("Hi") == "Hi");
    // A page's endless message is cut, between characters.
    CHECK(pageDialogText(std::string(kPageDialogBytes, 'A')).size() == kPageDialogBytes);
    CHECK(pageDialogText(std::string(1000000, 'A')) == std::string(kPageDialogBytes, 'A') + "\u2026");
    CHECK(cutText("a\u00e9\u00e9", 4) == "a\u00e9\u2026");
    CHECK(cutText("a\u00e9", 3) == "a\u00e9");

    CHECK(resetQuestion() == stockText("Config_Confirm_SaveDeleteFirst"));
    CHECK(resetAnswer(true) == stockText("Config_Msg_SaveDeleted"));
    CHECK(resetAnswer(false) == ownText("Own_Config_ResetFailed"));
    CHECK(deleteLoginsAnswer(true) == stockText("Config_Msg_DeletedAllPassword"));
    CHECK(deleteLoginsAnswer(false) == ownText("Own_Config_DeleteLoginsFailed"));
    CHECK(pageDialogText(stockText("Config_Title")) == stockText("Config_Title"));

    if (failures)
        std::printf("%d failed\n", failures);
    else
        std::printf("dialog-kinds-test: all passed\n");
    return failures ? 1 : 0;
}
