// Which keyboards get the Copy and Paste buttons beside the keys, BtnSWKBDCopipe.

#pragma once

namespace BiscottiWeb {

enum class KeyboardUse {
    // The address and a search: both are text someone copies from or pastes in.
    Address,
    // A page's text field or a bookmark's title or address.
    Text,
    // A password or a PIN.
    Secret,
    // A port number.
    Number,
};

// Whether the keyboard shows the two buttons. A secret never does, so a copy can't carry one out.
inline bool keyboardCopyPaste(bool enabled, KeyboardUse use)
{
    return enabled && (use == KeyboardUse::Address || use == KeyboardUse::Text);
}

} // namespace BiscottiWeb
