// Mac checks of ImageShare.h: which settings open an address and which show the offline page.
#include "../src/ImageShare.h"

#include <cstdio>
#include <string>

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
    // Empty, from both places, is the offline page with nothing to say.
    auto target = imageShareTarget("", nullptr);
    CHECK(target.url.empty() && target.rejected.empty());
    target = imageShareTarget("", "");
    CHECK(target.url.empty() && target.rejected.empty());

    // A good address opens as it is.
    target = imageShareTarget("https://share.example/photos?a=1#top", nullptr);
    CHECK(target.url == "https://share.example/photos?a=1#top" && target.rejected.empty());
    target = imageShareTarget("HTTP://192.168.1.5:8080/", nullptr);
    CHECK(target.url == "HTTP://192.168.1.5:8080/");

    // The environment goes over the file, including over a bad one, and an empty one doesn't.
    target = imageShareTarget("https://file.example/", "https://env.example/");
    CHECK(target.url == "https://env.example/");
    target = imageShareTarget("ftp://file.example/", "https://env.example/");
    CHECK(target.url == "https://env.example/" && target.rejected.empty());
    target = imageShareTarget("https://file.example/", "");
    CHECK(target.url == "https://file.example/");
    target = imageShareTarget("https://file.example/", "file:///etc/passwd");
    CHECK(target.url.empty() && !target.rejected.empty());

    // Anything else is turned down with a reason.
    for (const char* bad : { "ftp://share.example/", "file:///sd/x.html", "javascript:alert(1)", "data:text/html,hi", "share.example",
             "biscottiweb:about", "https://", "http:///path", "https://?q=1", "https://a b.example/", "https://a.example/\n", "https:/share.example" }) {
        target = imageShareTarget(bad, nullptr);
        if (!target.url.empty() || target.rejected.empty())
            std::printf("not turned down: %s\n", bad);
        CHECK(target.url.empty() && !target.rejected.empty());
    }

    // The length cap is 2048, the edge included.
    std::string longest = "https://a.example/" + std::string(kImageShareURLMax - 18, 'x');
    CHECK(longest.size() == kImageShareURLMax);
    CHECK(!imageShareTarget(longest, nullptr).url.empty());
    CHECK(imageShareTarget(longest + "x", nullptr).url.empty());
    CHECK(!imageShareTarget(longest + "x", nullptr).rejected.empty());

    if (failures)
        std::fprintf(stderr, "%d checks failed\n", failures);
    else
        std::puts("image-share-test: ok");
    return failures ? 1 : 0;
}
