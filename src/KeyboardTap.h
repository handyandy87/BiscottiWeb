// A tap on the page while a page field's keyboard is up, kept apart from the session so the Mac can
// test it: the page gets its mousedown, mouseup and click first, and the keyboard goes after them,
// so a suggestion list under the field still has its item under the finger when the click lands.
#pragma once

namespace BiscottiWeb {

enum class TapKeyboard {
    // Nothing for the keyboard to do: none was up, or focus moving dealt with it.
    Leave,
    // The tap was on the field the keyboard is for, which still has focus.
    Keep,
    // The tap was somewhere else on the page. The keyboard goes with no answer, so what the page
    // put in the field, a picked suggestion say, stays.
    Close,
};

// keyboardUp is whether a page field's keyboard was up for this page when the tap began,
// focusChanged whether a field took focus during the click, fieldFocused whether a text field has
// focus after it and inside whether the tap landed in that field.
inline TapKeyboard afterTap(bool keyboardUp, bool focusChanged, bool fieldFocused, bool inside)
{
    if (!keyboardUp || focusChanged)
        return TapKeyboard::Leave;
    if (fieldFocused && inside)
        return TapKeyboard::Keep;
    return TapKeyboard::Close;
}

// What happened to focus while a tap's Down and Up ran. The field losing focus in the middle of one
// doesn't take the keyboard down there and then; the session asks after the click.
class TapFocus {
public:
    void begin()
    {
        m_inTap = true;
        m_blurred = false;
        m_focused = false;
    }
    // The field lost focus. True when a tap is running, so the keyboard waits for its end.
    bool blurred()
    {
        if (m_inTap)
            m_blurred = true;
        return m_inTap;
    }
    // A field took focus.
    void focused()
    {
        if (m_inTap)
            m_focused = true;
    }
    struct Seen {
        bool blurred { false };
        bool focused { false };
    };
    Seen end()
    {
        m_inTap = false;
        return { m_blurred, m_focused };
    }
    bool inTap() const { return m_inTap; }

private:
    bool m_inTap { false };
    bool m_blurred { false };
    bool m_focused { false };
};

// A tap at a point: click runs the page's Down and Up, which may report focus to tapFocus, field
// says after it whether a text field has focus and whether the tap is inside it, and close takes
// the keyboard down. Returns what afterTap made of it.
template<typename Click, typename Field, typename Close>
TapKeyboard tapWithKeyboard(TapFocus& tapFocus, bool keyboardUp, Click click, Field field, Close close)
{
    tapFocus.begin();
    click();
    auto seen = tapFocus.end();
    bool inside = false;
    bool focused = field(inside);
    auto what = afterTap(keyboardUp, seen.focused, focused, inside);
    // A blur the tap held back takes the keyboard down now, unless a field took focus after it.
    if (what == TapKeyboard::Close || (seen.blurred && !seen.focused))
        close(seen.blurred);
    return what;
}

} // namespace BiscottiWeb
