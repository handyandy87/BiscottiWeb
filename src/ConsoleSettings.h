// What the console's own settings say, read once at start: the system's proxy, and the language and
// region the user agents carry.

#pragma once

#include <string>

namespace BiscottiWeb {

struct ConsoleSettings {
    // The proxy of the connection the console starts with, on with a host and a port to send to.
    bool proxy { false };
    std::string proxyHost;
    int proxyPort { 0 };
    // Two letters, lowercase, "en" when it can't be read.
    std::string language { "en" };
    // US, EU or JP, US when it can't be read.
    std::string region { "US" };
};

ConsoleSettings readConsoleSettings();

// What LoginStore seals logins.bin with: the console's serial number and its code, which never go
// to the log or the card. Empty when they can't be read.
std::string loginKeyMaterial();

// Whether the console's connection is up. True when it can't be asked.
bool consoleConnected();

} // namespace BiscottiWeb
