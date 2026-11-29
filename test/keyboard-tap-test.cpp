// Mac checks of KeyboardTap.h: a tap on the page with a field's keyboard up, against a fake page
// that writes down the events it sees and a fake keyboard.
#include "../src/KeyboardTap.h"

#include <cstdio>
#include <string>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

// The page: a field with focus and a suggestion list under it. keepFocus is a list whose mousedown
// calls preventDefault, so the field keeps focus; without it the field blurs at mousedown.
struct FakePage {
    std::string events;
    bool fieldFocused { true };
    bool keepFocus { true };
    bool otherField { false };
    bool keyboardUp { true };
    TapFocus* tapFocus { nullptr };

    void note(const char* event)
    {
        if (!events.empty())
            events += ",";
        events += event;
    }
    // The session's textFieldBlurred: the keyboard goes now unless a tap holds it.
    void blur()
    {
        note("blur");
        fieldFocused = false;
        if (!tapFocus->blurred())
            close("now");
    }
    void close(const char* when)
    {
        keyboardUp = false;
        note(when);
    }
    void tap(bool onField)
    {
        note("mousedown");
        if (otherField) {
            note("focus");
            tapFocus->focused();
            // FieldFocus's Drop for a field on the same page.
            close("drop");
        } else if (!onField && !keepFocus)
            blur();
        note("mouseup");
        note("click");
    }
};

static TapKeyboard run(FakePage& page, bool onField)
{
    TapFocus tapFocus;
    page.tapFocus = &tapFocus;
    return tapWithKeyboard(
        tapFocus, page.keyboardUp, [&] { page.tap(onField); },
        [&](bool& inside) {
            inside = onField;
            return page.fieldFocused || page.otherField;
        },
        [&](bool blurred) { page.close(blurred ? "close after blur" : "close"); });
}

int main()
{
    // A suggestion list that keeps the field focused: the click lands, then the keyboard goes and
    // the field keeps what the page picked.
    FakePage list;
    CHECK(run(list, false) == TapKeyboard::Close);
    CHECK(list.events == "mousedown,mouseup,click,close");
    CHECK(list.fieldFocused && !list.keyboardUp);

    // A list that hides on blur: the page's blur comes at mousedown as in any browser, but the
    // keyboard goes after the click, not between mousedown and click.
    FakePage hides;
    hides.keepFocus = false;
    CHECK(run(hides, false) == TapKeyboard::Close);
    CHECK(hides.events == "mousedown,blur,mouseup,click,close after blur");

    // A tap in the field itself keeps the keyboard.
    FakePage field;
    CHECK(run(field, true) == TapKeyboard::Keep);
    CHECK(field.events == "mousedown,mouseup,click");
    CHECK(field.keyboardUp);

    // A tap on another field: focus moving dropped the keyboard already, nothing more.
    FakePage other;
    other.otherField = true;
    CHECK(run(other, false) == TapKeyboard::Leave);
    CHECK(other.events == "mousedown,focus,drop,mouseup,click");

    // No keyboard up: the tap is only a click.
    FakePage none;
    none.keyboardUp = false;
    CHECK(run(none, false) == TapKeyboard::Leave);
    CHECK(none.events == "mousedown,mouseup,click");

    // A blur held back with the switch off (no keyboard counted as up) still closes after the click.
    FakePage off;
    off.keepFocus = false;
    TapFocus offFocus;
    off.tapFocus = &offFocus;
    auto offWhat = tapWithKeyboard(
        offFocus, false, [&] { off.tap(false); }, [&](bool& inside) { inside = false; return off.fieldFocused; },
        [&](bool blurred) { off.close(blurred ? "close after blur" : "close"); });
    CHECK(offWhat == TapKeyboard::Leave);
    CHECK(off.events == "mousedown,blur,mouseup,click,close after blur");

    // Outside a tap, a blur takes the keyboard down at once, as before.
    TapFocus idle;
    CHECK(!idle.blurred());
    CHECK(!idle.inTap());

    CHECK(afterTap(true, false, false, false) == TapKeyboard::Close);
    CHECK(afterTap(true, false, true, false) == TapKeyboard::Close);
    CHECK(afterTap(true, true, true, true) == TapKeyboard::Leave);
    CHECK(afterTap(false, false, true, true) == TapKeyboard::Leave);

    if (failures) {
        std::printf("keyboard-tap-test: %d failed\n", failures);
        return 1;
    }
    std::printf("keyboard-tap-test: ok\n");
    return 0;
}
