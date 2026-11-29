// Mac checks of ProxyInput.h: which proxy ports and servers the page accepts.
#include "../src/ProxyInput.h"

#include <cstdio>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

int main()
{
    CHECK(proxyPortOk("1") && proxyPortOk("8080") && proxyPortOk("65535") && proxyPortOk("00080"));
    // 0 is no port a proxy listens on.
    CHECK(!proxyPortOk("0") && !proxyPortOk("00000"));
    CHECK(!proxyPortOk("") && !proxyPortOk("65536") && !proxyPortOk("99999") && !proxyPortOk("123456"));
    CHECK(!proxyPortOk("80a") && !proxyPortOk("-1") && !proxyPortOk(" 80") && !proxyPortOk("8 0"));
    CHECK(proxyServerOk("proxy.example.com") && proxyServerOk("") && proxyServerOk("10.0.0.2"));
    CHECK(!proxyServerOk("proxy example") && !proxyServerOk("proxy\n") && !proxyServerOk("a\tb"));

    if (failures) {
        std::printf("proxy-input-test: %d failed\n", failures);
        return 1;
    }
    std::printf("proxy-input-test: ok\n");
    return 0;
}
