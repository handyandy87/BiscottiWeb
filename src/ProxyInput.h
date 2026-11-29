// Whether what the proxy page holds can be a proxy: a port that is a number from 1 to 65535, and a
// server with no space, tab or line break in it.

#pragma once

#include <cstdlib>
#include <string>

namespace BiscottiWeb {

inline bool proxyPortOk(const std::string& port)
{
    if (port.empty() || port.size() > 5 || port.find_first_not_of("0123456789") != std::string::npos)
        return false;
    unsigned long number = strtoul(port.c_str(), nullptr, 10);
    return number >= 1 && number <= 65535;
}

inline bool proxyServerOk(const std::string& server)
{
    return server.find_first_of(" \t\r\n") == std::string::npos;
}

} // namespace BiscottiWeb
