// Loads the private English message pack for tests that draw or compare stock text.
#pragma once

#include "../src/Messages.h"

#include <cstdio>
#include <fstream>
#include <sstream>

inline std::string readMessagePack(const std::string& path)
{
    std::ifstream in(path, std::ios::binary);
    std::stringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

inline bool loadStockMessages()
{
    auto english = readMessagePack("../../reference/browser-ui/vendor/messages/US_English.msbt");
    if (english.empty()) {
        std::printf("stock messages: US_English.msbt missing, test skipped\n");
        return false;
    }
    return BiscottiWeb::Messages::active().load(english, {});
}

// US English with another pack over it, like a console in that language. False when either is
// missing.
inline bool loadStockMessages(const std::string& pack)
{
    auto english = readMessagePack("../../reference/browser-ui/vendor/messages/US_English.msbt");
    auto local = readMessagePack("../../reference/browser-ui/vendor/messages/" + pack + ".msbt");
    if (english.empty() || local.empty()) {
        std::printf("stock messages: %s missing, test skipped\n", english.empty() ? "US_English.msbt" : (pack + ".msbt").c_str());
        return false;
    }
    return BiscottiWeb::Messages::active().load(english, local);
}
