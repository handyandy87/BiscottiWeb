// Account.h through nn::act, the console's account service.

#include "Account.h"

#include <cstdint>
#include <nn/act.h>

namespace BiscottiWeb {

namespace {

void appendUTF8(std::string& out, uint32_t codePoint)
{
    if (codePoint < 0x80)
        out += static_cast<char>(codePoint);
    else if (codePoint < 0x800) {
        out += static_cast<char>(0xc0 | codePoint >> 6);
        out += static_cast<char>(0x80 | (codePoint & 0x3f));
    } else if (codePoint < 0x10000) {
        out += static_cast<char>(0xe0 | codePoint >> 12);
        out += static_cast<char>(0x80 | (codePoint >> 6 & 0x3f));
        out += static_cast<char>(0x80 | (codePoint & 0x3f));
    } else {
        out += static_cast<char>(0xf0 | codePoint >> 18);
        out += static_cast<char>(0x80 | (codePoint >> 12 & 0x3f));
        out += static_cast<char>(0x80 | (codePoint >> 6 & 0x3f));
        out += static_cast<char>(0x80 | (codePoint & 0x3f));
    }
}

} // namespace

std::string miiName()
{
    std::string name;
    if (nn::act::Initialize().IsFailure())
        return name;
    // UTF-16, ending at the first 0 or the end of the array. A surrogate without its pair comes out
    // as U+FFFD.
    int16_t units[nn::act::MiiNameSize] = { };
    if (nn::act::GetMiiName(units).IsSuccess()) {
        for (size_t at = 0; at < nn::act::MiiNameSize && units[at]; ++at) {
            uint32_t unit = static_cast<uint16_t>(units[at]);
            uint32_t next = at + 1 < nn::act::MiiNameSize ? static_cast<uint16_t>(units[at + 1]) : 0;
            if (unit >= 0xd800 && unit < 0xdc00 && next >= 0xdc00 && next < 0xe000) {
                appendUTF8(name, 0x10000 + ((unit - 0xd800) << 10) + (next - 0xdc00));
                ++at;
            } else
                appendUTF8(name, unit >= 0xd800 && unit < 0xe000 ? 0xfffd : unit);
        }
    }
    nn::act::Finalize();
    return name;
}

int accountSlot()
{
    if (nn::act::Initialize().IsFailure())
        return 0;
    int slot = nn::act::GetSlotNo();
    nn::act::Finalize();
    return slot;
}

uint32_t accountId()
{
    if (nn::act::Initialize().IsFailure())
        return 0;
    uint32_t id = nn::act::GetPersistentId();
    nn::act::Finalize();
    return id;
}

} // namespace BiscottiWeb
