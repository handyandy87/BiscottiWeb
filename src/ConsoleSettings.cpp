#include "ConsoleSettings.h"

#include "ConsoleProxy.h"

#include <coreinit/mcp.h>
#include <coreinit/userconfig.h>
#include <cstdio>
#include <cstring>

namespace BiscottiWeb {

ConsoleSettings readConsoleSettings()
{
    ConsoleSettings settings;
    Biscotti::Net::ConsoleProxy proxy = Biscotti::Net::consoleProxy();
    if (proxy.usable()) {
        settings.proxy = true;
        settings.proxyHost = proxy.host;
        settings.proxyPort = proxy.port;
    }

    // cafe.language by the console's own numbering.
    static const char* const kLanguages[] = { "ja", "en", "fr", "de", "it", "es", "zh", "ko", "nl", "pt", "ru", "zh" };
    uint32_t language = 1;
    UCHandle user = UCOpen();
    if (user >= 0) {
        UCSysConfig key;
        memset(&key, 0, sizeof(key));
        snprintf(key.name, sizeof(key.name), "%s", "cafe.language");
        key.access = 0x777;
        key.dataType = UC_DATATYPE_UNSIGNED_INT;
        key.dataSize = sizeof(language);
        key.data = &language;
        if (UCReadSysConfig(user, 1, &key) != UC_ERROR_OK || key.error != UC_ERROR_OK)
            language = 1;
        UCClose(user);
    }
    if (language < sizeof(kLanguages) / sizeof(kLanguages[0]))
        settings.language = kLanguages[language];

    int mcp = MCP_Open();
    if (mcp >= 0) {
        alignas(0x40) MCPSysProdSettings product;
        memset(&product, 0, sizeof(product));
        if (MCP_GetSysProdSettings(mcp, &product) == 0) {
            if (product.product_area == MCP_REGION_EUROPE)
                settings.region = "EU";
            else if (product.product_area == MCP_REGION_JAPAN)
                settings.region = "JP";
        }
        MCP_Close(mcp);
    }
    return settings;
}

std::string loginKeyMaterial()
{
    std::string material;
    int mcp = MCP_Open();
    if (mcp < 0)
        return material;
    alignas(0x40) MCPSysProdSettings product;
    memset(&product, 0, sizeof(product));
    if (MCP_GetSysProdSettings(mcp, &product) == 0) {
        std::string serial(product.serial_id, strnlen(product.serial_id, sizeof(product.serial_id)));
        std::string code(product.code_id, strnlen(product.code_id, sizeof(product.code_id)));
        if (!serial.empty())
            material = "Biscotti Web logins\n" + code + "\n" + serial;
    }
    memset(&product, 0, sizeof(product));
    MCP_Close(mcp);
    return material;
}

bool consoleConnected()
{
    bool connected = true;
    if (nn::ac::Initialize().IsSuccess() && nn::ac::IsApplicationConnected(&connected).IsFailure())
        connected = true;
    return connected;
}

} // namespace BiscottiWeb
