// Mac checks of TestPages.h: the About page's link opens the test pages once, Back to the entry
// with the fragment doesn't open them again, and web pages can't trigger it.
#include "../src/TestPages.h"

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
    const std::string about = "data:text/html;charset=utf-8;base64,PGh0bWw+";
    const std::string tapped = about + kTestPagesFragment;
    CHECK(testPagesTap(tapped, about));
    CHECK(!testPagesTap(tapped, kTestPagesURL));
    CHECK(!testPagesTap(tapped, tapped));
    CHECK(!testPagesTap(about, about));
    CHECK(!testPagesTap(about + "#other", about));
    CHECK(!testPagesTap(std::string("https://example.com/") + kTestPagesFragment, "https://example.com/"));
    CHECK(!testPagesTap(kTestPagesFragment, ""));
    if (failures)
        return 1;
    std::printf("test-pages-test: passed\n");
    return 0;
}
