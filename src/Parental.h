// What the console's Parental Controls restrict for the account playing, read from the system config
// the way the console browser reads it: one key at a time, a key that can't be read restricting
// nothing.

#pragma once

#include <string>

namespace BiscottiWeb {

struct ParentalControls {
    // The account's Parental Controls slot, the %d in p_acct%d, -1 when it couldn't be had, which
    // leaves every flag below unread.
    int slot { -1 };
    // Each flag's raw byte, -1 when its key couldn't be read.
    int dataManageByte { -1 };
    int internetSettingByte { -1 };
    int internetBrowserByte { -1 };
    // p_acct.data_manage, which asks for the PIN before Reset Save Data.
    bool dataManage { false };
    // p_acct.int_setting, which asks for the PIN before Proxy Settings and turns Set User Agent and
    // Developer Tools away with no PIN offered.
    bool internetSetting { false };
    // p_acct.int_browser. The console browser doesn't check it itself, since the Wii U Menu holds
    // the whole app back.
    bool internetBrowser { false };
    // parent.pin_code, up to 5 bytes, and whether it was read.
    bool pinRead { false };
    std::string pin;
};

// Reads the flags for the account playing and the PIN.
ParentalControls readParentalControls();
// Whether entered is the PIN, compared as the console browser does, byte for byte over the first 5.
// False when the PIN wasn't read.
bool parentalPinMatches(const ParentalControls&, const std::string& entered);

} // namespace BiscottiWeb
