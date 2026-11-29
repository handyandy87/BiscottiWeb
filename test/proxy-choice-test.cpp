// Mac checks of ProxyChoice.h: the Proxy page's proxy wins, the console's applies when it's off, and a
// console proxy that can't be used applies nothing.
#include "../src/ProxyChoice.h"

#include <cstdio>

using namespace BiscottiWeb;

static int failures;

static void check(bool ok, const char* what)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        ++failures;
    }
}

static Biscotti::Net::ConsoleProxy fake(bool enabled, const char* host, int port)
{
    Biscotti::Net::ConsoleProxy proxy;
    proxy.enabled = enabled;
    proxy.host = host;
    proxy.port = port;
    return proxy;
}

int main()
{
    auto app = chooseProxy(true, "proxy.home", "8080", true, fake(true, "console.lan", 3128));
    check(app.source == ProxyChoice::Source::App && app.host == "proxy.home" && app.port == 8080 && app.useAuthentication, "the page's proxy wins over the console's");

    auto console = chooseProxy(false, "stale", "1", true, fake(true, "console.lan", 3128));
    check(console.source == ProxyChoice::Source::Console && console.host == "console.lan" && console.port == 3128 && !console.useAuthentication,
        "with the page's proxy off the console's applies");

    check(chooseProxy(false, "", "", false, fake(false, "console.lan", 3128)).source == ProxyChoice::Source::None, "a console proxy that's off applies nothing");
    check(chooseProxy(false, "", "", false, fake(true, "", 3128)).source == ProxyChoice::Source::None, "no host applies nothing");
    check(chooseProxy(false, "", "", false, fake(true, "console.lan", 0)).source == ProxyChoice::Source::None, "port 0 applies nothing");
    check(chooseProxy(false, "", "", false, fake(true, "console.lan", 70000)).source == ProxyChoice::Source::None, "a port over 65535 applies nothing");

    Biscotti::Net::setConsoleProxySource([] { return fake(true, "source.lan", 8888); });
    auto read = chooseProxy(false, "", "", false, Biscotti::Net::consoleProxy());
    check(read.source == ProxyChoice::Source::Console && read.host == "source.lan" && read.port == 8888, "the engine's getter feeds the choice");
    Biscotti::Net::setConsoleProxySource({ });

    // The app's own fetches follow the same choice: the page's server as a URL with its user and
    // password escaped, the console's left to the fetcher, and none.
    auto withUser = chooseProxy(true, "proxy.home", "8080", true, fake(true, "console.lan", 3128));
    check(fetchProxy(withUser, "me@home", "p:w/d").url == "http://me%40home:p%3Aw%2Fd@proxy.home:8080" && !fetchProxy(withUser, "me", "x").console,
        "the page's proxy with a user");
    check(fetchProxy(app, "", "").url == "http://proxy.home:8080", "the page's proxy with authentication but no user name");
    auto noUser = chooseProxy(true, "::1", "3128", false, fake(false, "", 0));
    check(fetchProxy(noUser, "me", "x").url == "http://[::1]:3128", "no user without authentication, an IPv6 host in brackets");
    check(fetchProxy(console, "me", "x").url.empty() && fetchProxy(console, "me", "x").console, "the console's proxy is left to the fetcher");
    auto none = chooseProxy(false, "", "", false, fake(false, "", 0));
    check(fetchProxy(none, "", "").url.empty() && !fetchProxy(none, "", "").console, "no proxy at all");

    FetchProxyBox box;
    unsigned seen = 0;
    FetchProxy got;
    check(!box.changed(seen, got), "a box nobody has set keeps the fetcher's own options");
    box.set(fetchProxy(withUser, "", ""));
    check(box.changed(seen, got) && got.url == "http://proxy.home:8080", "a set reaches the fetcher");
    check(!box.changed(seen, got), "once");
    box.set(fetchProxy(none, "", ""));
    check(box.changed(seen, got) && got.url.empty() && !got.console, "and a later set too");

    if (failures)
        return 1;
    printf("proxy-choice-test ok\n");
    return 0;
}
