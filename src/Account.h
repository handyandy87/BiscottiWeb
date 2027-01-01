// The user signed in on the console, for what Biscotti Web shows of them.

#pragma once

#include <cstdint>
#include <string>

namespace BiscottiWeb {

// Their Mii's name in UTF-8, which the bookmark book's title carries. Empty when the console's
// account service can't be reached or has no name.
std::string miiName();

// The account slot, 1 to 12, of the user signed in, 0 when the account service can't say.
int accountSlot();

// That user's persistent id, which the console never gives another user, 0 when it can't say.
uint32_t accountId();

} // namespace BiscottiWeb
