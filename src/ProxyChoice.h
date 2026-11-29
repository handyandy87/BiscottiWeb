// Which proxy the engine's page loads use: the one set on the Proxy page when it's on, else the
// console's own from its network settings, else none. Plain C++ so the Mac can test it.

#pragma once

#include "ConsoleProxy.h"

#include <cstdlib>
#include <mutex>
#include <string>

namespace BiscottiWeb {

struct ProxyChoice {
    enum class Source { None, App, Console };
    Source source { Source::None };
    std::string host;
    unsigned port { 0 };
    bool useAuthentication { false };
};

// The page's server and port come as typed. The console's comes from Biscotti::Net::consoleProxy().
inline ProxyChoice chooseProxy(bool appUse, const std::string& appServer, const std::string& appPort, bool appAuthentication,
    const Biscotti::Net::ConsoleProxy& console)
{
    ProxyChoice choice;
    if (appUse) {
        choice.source = ProxyChoice::Source::App;
        choice.host = appServer;
        choice.port = static_cast<unsigned>(strtoul(appPort.c_str(), nullptr, 10));
        choice.useAuthentication = appAuthentication;
    } else if (console.usable()) {
        choice.source = ProxyChoice::Source::Console;
        choice.host = console.host;
        choice.port = static_cast<unsigned>(console.port);
    }
    return choice;
}

inline const char* proxySourceName(ProxyChoice::Source source)
{
    switch (source) {
    case ProxyChoice::Source::App:
        return "the Proxy page's";
    case ProxyChoice::Source::Console:
        return "the console's";
    case ProxyChoice::Source::None:
        break;
    }
    return "none";
}

// Where the app's own fetches go (site icons, search suggestions, ad lists), so they follow the
// same choice as pages.
struct FetchProxy {
    // The Proxy page's server as a proxy URL, with the user and password in it when it asks for
    // them. Empty for the console's and for none. It holds the password, so it never goes in the log.
    std::string url;
    // Whether the fetcher takes the console's proxy itself, which keeps it off the local network.
    bool console { false };
};

inline std::string proxyUrlEscape(const std::string& text)
{
    static const char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : text) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.' || c == '_' || c == '~')
            out += static_cast<char>(c);
        else {
            out += '%';
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}

inline FetchProxy fetchProxy(const ProxyChoice& choice, const std::string& user, const std::string& password)
{
    FetchProxy proxy;
    if (choice.source == ProxyChoice::Source::Console)
        proxy.console = true;
    if (choice.source != ProxyChoice::Source::App)
        return proxy;
    std::string host = choice.host.find(':') != std::string::npos && choice.host[0] != '[' ? "[" + choice.host + "]" : choice.host;
    std::string login = choice.useAuthentication && !user.empty() ? proxyUrlEscape(user) + ":" + proxyUrlEscape(password) + "@" : std::string();
    proxy.url = "http://" + login + host + ":" + std::to_string(choice.port);
    return proxy;
}

// The current FetchProxy, set on the main thread and read by the fetching threads before each
// request. changed() is true once for each set() after the generation the caller last saw, so a
// fetcher that hasn't seen a set() keeps the options it was made with.
class FetchProxyBox {
public:
    void set(FetchProxy proxy)
    {
        std::lock_guard<std::mutex> hold(m_lock);
        m_proxy = std::move(proxy);
        ++m_generation;
    }
    bool changed(unsigned& seen, FetchProxy& proxy) const
    {
        std::lock_guard<std::mutex> hold(m_lock);
        if (seen == m_generation)
            return false;
        seen = m_generation;
        proxy = m_proxy;
        return true;
    }

private:
    mutable std::mutex m_lock;
    FetchProxy m_proxy;
    unsigned m_generation { 0 };
};

} // namespace BiscottiWeb
