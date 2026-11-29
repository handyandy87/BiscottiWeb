// Parental.h through nn::act for the slot and coreinit's user config for the keys.

#include "Parental.h"

#include <algorithm>
#include <coreinit/userconfig.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <nn/act.h>

namespace BiscottiWeb {

namespace {

constexpr size_t kPinBytes = 5;

// One key read on its own, the way the console browser reads each, with the access it asks for.
bool readKey(UCHandle handle, const char* name, UCDataType type, void* data, uint32_t size)
{
    UCSysConfig config;
    memset(&config, 0, sizeof(config));
    snprintf(config.name, sizeof(config.name), "%s", name);
    config.access = 0x777;
    config.dataType = type;
    config.dataSize = size;
    config.data = data;
    return UCReadSysConfig(handle, 1, &config) == UC_ERROR_OK && config.error == UC_ERROR_OK;
}

// A flag's byte, -1 when it can't be read.
int readFlag(UCHandle handle, int slot, const char* key)
{
    char name[64];
    snprintf(name, sizeof(name), "p_acct%d.%s", slot, key);
    uint8_t value = 0;
    if (!readKey(handle, name, UC_DATATYPE_UNSIGNED_BYTE, &value, sizeof(value)))
        return -1;
    return value;
}

// The console browser clamps the byte as a signed one, so anything from 1 to 127 restricts.
bool restricts(int byte)
{
    return byte >= 1 && byte <= 127;
}

} // namespace

ParentalControls readParentalControls()
{
    ParentalControls controls;
    if (nn::act::Initialize().IsFailure())
        return controls;
    nn::act::SlotNo slot = 0;
    bool haveSlot = nn::act::GetParentalControlsSlotNoEx(&slot, nn::act::GetSlotNo()).IsSuccess();
    nn::act::Finalize();

    UCHandle handle = UCOpen();
    if (handle < 0)
        return controls;
    if (haveSlot) {
        controls.slot = slot;
        controls.dataManageByte = readFlag(handle, slot, "data_manage");
        controls.internetSettingByte = readFlag(handle, slot, "int_setting");
        controls.internetBrowserByte = readFlag(handle, slot, "int_browser");
        controls.dataManage = restricts(controls.dataManageByte);
        controls.internetSetting = restricts(controls.internetSettingByte);
        controls.internetBrowser = restricts(controls.internetBrowserByte);
    }
    char pin[kPinBytes + 1] = { };
    if (readKey(handle, "parent.pin_code", UC_DATATYPE_STRING, pin, kPinBytes)) {
        controls.pinRead = true;
        controls.pin = pin;
    }
    UCClose(handle);
    return controls;
}

bool parentalPinMatches(const ParentalControls& controls, const std::string& entered)
{
    if (!controls.pinRead)
        return false;
    char pin[kPinBytes] = { };
    char typed[kPinBytes] = { };
    memcpy(pin, controls.pin.data(), std::min(controls.pin.size(), kPinBytes));
    memcpy(typed, entered.data(), std::min(entered.size(), kPinBytes));
    return !memcmp(pin, typed, kPinBytes);
}

} // namespace BiscottiWeb
