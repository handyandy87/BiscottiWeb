// Mac checks of InlineEditModel.h: the strip coming and going with swkbd's keys, the selection
// label, and a finger on Copy or Paste against one that goes to the keys.
#include "../src/InlineEditModel.h"

#include <cstdio>

using namespace BiscottiWeb;
using Button = InlineEditModel::Button;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

// InlineInputOverlay's InBoard and OutBoard, StringSelectionInBoard, and the button's Decide.
constexpr float kIn = 20;
constexpr float kOut = 10;
constexpr float kSelection = 3;
constexpr float kDecide = 9;

static void comesAndGoes()
{
    InlineEditModel model;
    CHECK(!model.showing(0, kOut));
    CHECK(!model.moving(0, kIn, kOut, kSelection, kDecide));
    CHECK(!model.update(false, true, 0));
    CHECK(!model.selected());

    CHECK(model.update(true, false, 1000));
    CHECK(model.up() && model.showing(1000, kOut));
    CHECK(model.moving(1000 + 300, kIn, kOut, kSelection, kDecide));
    CHECK(model.frame(1000 + 300) > 17.9f && model.frame(1000 + 300) < 18.1f);
    CHECK(!model.moving(1000 + 400, kIn, kOut, kSelection, kDecide));
    CHECK(!model.update(true, false, 1500));

    CHECK(model.update(true, true, 2000));
    CHECK(model.selected() && model.everSelected());
    CHECK(model.moving(2000 + 16, kIn, kOut, kSelection, kDecide));
    CHECK(!model.moving(2000 + 60, kIn, kOut, kSelection, kDecide));

    // The keys going takes the selection with them.
    CHECK(model.update(false, true, 3000));
    CHECK(!model.up() && !model.selected());
    CHECK(model.showing(3000 + 150, kOut));
    CHECK(!model.showing(3000 + 200, kOut));
}

using Settle = InlineEditModel::Settle;

static void fingers()
{
    InlineEditModel model;
    Button chose = Button::None;
    unsigned typed = 0;
    // No strip, nothing taken.
    CHECK(!model.touch(true, Button::Copy, true, true, 0, typed));
    CHECK(!model.touch(false, Button::None, true, true, 0, typed));
    model.update(true, false, 0);

    // Down on Copy and up again waits, then chooses it once the text hasn't changed.
    CHECK(model.touch(true, Button::Copy, true, true, 100, typed));
    CHECK(model.pressed() == Button::Copy);
    CHECK(model.touch(false, Button::None, true, true, 150, typed));
    CHECK(model.waiting());
    CHECK(model.pressed() == Button::None);
    CHECK(model.settle(150 + 100, typed, chose) == Settle::None && chose == Button::None);
    CHECK(model.settle(150 + 250, typed, chose) == Settle::Chose);
    CHECK(chose == Button::Copy);
    CHECK(model.decided() == Button::Copy);
    CHECK(model.moving(150 + 260, kIn, kOut, kSelection, kDecide));
    CHECK(!model.waiting());
    CHECK(model.settle(150 + 300, typed, chose) == Settle::None);

    // Sliding off Paste before the lift chooses nothing, and the strip keeps the finger.
    CHECK(model.touch(true, Button::Paste, true, true, 1000, typed));
    CHECK(model.touch(true, Button::None, true, true, 1016, typed));
    CHECK(model.pressed() == Button::None);
    CHECK(model.touch(false, Button::None, true, true, 1032, typed));
    CHECK(!model.waiting());

    // A finger that starts on the keys stays theirs, even over a button.
    CHECK(!model.touch(true, Button::None, true, true, 2000, typed));
    CHECK(!model.touch(true, Button::Copy, true, true, 2016, typed));
    CHECK(!model.touch(false, Button::None, true, true, 2032, typed));
    CHECK(!model.waiting());

    // An invalid button takes the finger and does nothing.
    CHECK(model.touch(true, Button::Paste, true, false, 3000, typed));
    CHECK(model.touch(false, Button::None, true, false, 3016, typed));
    CHECK(!model.waiting());

    // The keys going lets go of a finger on a button, and of a tap that's waiting.
    CHECK(model.touch(true, Button::Copy, true, true, 4000, typed));
    model.update(false, false, 4016);
    CHECK(model.pressed() == Button::None);
    CHECK(!model.touch(false, Button::None, true, true, 4032, typed));
    model.update(true, false, 5000);
    CHECK(model.touch(true, Button::Copy, true, true, 5016, typed));
    CHECK(model.touch(false, Button::None, true, true, 5032, typed));
    CHECK(model.waiting());
    model.update(false, false, 5048);
    CHECK(!model.waiting());
}

// What the console log showed: two letters typed, then a tap on the first word of swkbd's suggestions,
// which is drawn over the Copy button's place. The word replaces what was typed, so the text changes
// within the wait and the tap is the keys', not Copy.
static void suggestionPick()
{
    InlineEditModel model;
    Button chose = Button::None;
    unsigned typed = 2;
    model.update(true, false, 0);

    CHECK(model.touch(true, Button::Copy, true, true, 1000, typed));
    CHECK(model.touch(false, Button::None, true, true, 1100, typed));
    CHECK(model.settle(1120, typed, chose) == Settle::None);
    ++typed;
    CHECK(model.settle(1140, typed, chose) == Settle::Keys);
    CHECK(chose == Button::None);
    CHECK(model.decided() == Button::None);
    CHECK(!model.waiting());
    CHECK(model.settle(1500, typed, chose) == Settle::None);

    // The same on Paste, and then a real Copy straight after still works.
    CHECK(model.touch(true, Button::Paste, true, true, 2000, typed));
    CHECK(model.touch(false, Button::None, true, true, 2100, typed));
    ++typed;
    CHECK(model.settle(2150, typed, chose) == Settle::Keys);
    CHECK(model.touch(true, Button::Copy, true, true, 3000, typed));
    CHECK(model.touch(false, Button::None, true, true, 3100, typed));
    CHECK(model.settle(3400, typed, chose) == Settle::Chose);
    CHECK(chose == Button::Copy);
}

int main()
{
    comesAndGoes();
    fingers();
    suggestionPick();
    if (failures)
        return 1;
    std::puts("inline-edit-test: ok");
    return 0;
}
