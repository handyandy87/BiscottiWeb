// What a page's field focus does to the keyboard up for one of its fields, kept apart from the
// session so the Mac can test it.
#pragma once

namespace BiscottiWeb {

enum class FocusMove {
    // Nothing for the keyboard to do.
    Leave,
    // The keyboard comes up for the field.
    Raise,
    // The keyboard was for another field, and its text can't go to this one.
    Drop,
};

// onShowingPage is whether the page is the tab showing, fieldKeyboard whether the keyboard up is for
// a page field, keyboardOnThisPage whether that field is on this page, keyboardUp whether any
// keyboard is up, canRaise whether input allows a new keyboard now.
inline FocusMove focusMove(bool onShowingPage, bool fieldKeyboard, bool keyboardOnThisPage, bool keyboardUp, bool canRaise)
{
    if (fieldKeyboard && keyboardOnThisPage)
        return FocusMove::Drop;
    if (onShowingPage && !keyboardUp && canRaise)
        return FocusMove::Raise;
    return FocusMove::Leave;
}

enum class LiveTarget {
    // The text goes into the focused field.
    Push,
    // Nothing is typed, and the keyboard stays.
    Skip,
    // The field the keyboard was raised for is gone or isn't the focused one.
    Drop,
};

// fieldKeyboard and havePage say a page field's keyboard is up for a page that's still there,
// focused is whether a text field has focus now, password whether that one is a password field.
inline LiveTarget liveTarget(bool fieldKeyboard, bool havePage, bool focused, bool password)
{
    if (!fieldKeyboard || !havePage)
        return LiveTarget::Skip;
    if (!focused || password)
        return LiveTarget::Drop;
    return LiveTarget::Push;
}

} // namespace BiscottiWeb
