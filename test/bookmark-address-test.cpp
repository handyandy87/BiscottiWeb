// Mac checks of BookmarkAddress.h: what an edited bookmark's URL keeps.
#include "../src/BookmarkAddress.h"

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
    // A bare site name loads, so it gets a scheme.
    CHECK(bookmarkAddress("example.com") == "http://example.com");
    CHECK(bookmarkAddress("  www.example.com/a/b?c=1#d \n") == "http://www.example.com/a/b?c=1#d");
    CHECK(bookmarkAddress("example.com?q=a.b") == "http://example.com?q=a.b");
    // What already has a scheme, or isn't a site name, stays as typed.
    CHECK(bookmarkAddress("https://example.com/") == "https://example.com/");
    CHECK(bookmarkAddress("HTTP://Example.com") == "HTTP://Example.com");
    CHECK(bookmarkAddress("data:text/html,hi") == "data:text/html,hi");
    CHECK(bookmarkAddress("localhost") == "localhost");
    CHECK(bookmarkAddress("192.168.1.1") == "192.168.1.1");
    CHECK(bookmarkAddress("two words.com") == "two words.com");
    CHECK(bookmarkAddress("") .empty() && bookmarkAddress(" \t").empty());
    CHECK(looksLikeSite("a.co") && !looksLikeSite("a.") && !looksLikeSite(".com") && !looksLikeSite("1.2.3.4"));

    // The address field: a query or fragment past ASCII loads, a host past ASCII searches.
    CHECK(!addressSearches("https://example.org?q=\xc3\xa9"));
    CHECK(!addressSearches("http://example.org#\xc3\xa9"));
    CHECK(!addressSearches("example.org?q=\xc3\xa9"));
    CHECK(!addressSearches("HTTPS://example.org/caf\xc3\xa9"));
    CHECK(addressSearches("https://caf\xc3\xa9.example/"));
    CHECK(addressSearches("") && addressSearches("two words") && addressSearches("https://") && addressSearches("https:///"));
    CHECK(addressSearches("ftp://example.org") && addressSearches("mailto:a@example.org") && addressSearches("cats"));
    CHECK(!addressSearches("example.com") && !addressSearches("http://localhost"));

    if (failures) {
        std::printf("bookmark-address-test: %d failed\n", failures);
        return 1;
    }
    std::printf("bookmark-address-test: ok\n");
    return 0;
}
