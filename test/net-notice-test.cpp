#include "StockMessages.h"

#include "NetNotice.h"

#include <cstdio>
#include <cstring>

using namespace BiscottiWeb;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

int main()
{
    if (!loadStockMessages())
        return 0;
    bool shown = false;
    CHECK(noNetworkNotice(1006, false, shown));
    CHECK(shown);
    CHECK(!noNetworkNotice(1006, false, shown));
    CHECK(!noNetworkNotice(1007, false, shown));
    CHECK(!noNetworkNotice(1006, true, shown));
    CHECK(!shown);
    CHECK(noNetworkNotice(1007, false, shown));
    shown = false;
    CHECK(!noNetworkNotice(1028, false, shown));
    CHECK(!shown);
    CHECK(!noNetworkNotice(1006, true, shown));
    CHECK(!stockText("Epub_Dialog_NetworkNotAvailable").empty());
    printf(failures ? "net-notice-test: %d failed\n" : "net-notice-test: all passed\n", failures);
    return failures != 0;
}
