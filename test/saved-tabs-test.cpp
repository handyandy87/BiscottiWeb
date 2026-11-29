// Mac checks of SavedTabs.h: what the tabs file keeps, and what a bad one does.
#include "../src/SavedTabs.h"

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
    SavedTabs saved;
    saved.tabs = { { "https://example.com/a?x=1#top", "Example\tone" }, { "", "" }, { "https://example.org/", "Two" } };
    saved.current = 2;
    SavedTabs back;
    CHECK(parseSavedTabs(serializeSavedTabs(saved), back));
    CHECK(back.tabs.size() == 3 && back.current == 2);
    CHECK(back.tabs[0].address == "https://example.com/a?x=1#top");
    CHECK(back.tabs[0].title == "Example\tone");
    CHECK(back.tabs[1].address.empty());

    // Six at most, going in and coming out.
    SavedTabs many;
    for (int index = 0; index < 9; ++index)
        many.tabs.push_back({ "http://h" + std::to_string(index) + ".test/", "t" });
    many.current = 8;
    std::string text = serializeSavedTabs(many);
    CHECK(parseSavedTabs(text, back) && back.tabs.size() == 6 && back.current == 5);
    // A file with eight in it keeps six.
    std::string eight = std::string(savedTabsFormat()) + "\n";
    for (int index = 0; index < 8; ++index)
        eight += "tab\thttp://h.test/" + std::to_string(index) + "\tt\n";
    CHECK(parseSavedTabs(eight, back) && back.tabs.size() == 6);

    // Not web pages: the start page comes back in their place.
    SavedTabs odd;
    odd.tabs = { { "data:text/html,hi", "x" }, { "file:///vol/x", "x" }, { "javascript:alert(1)", "x" }, { "https://", "x" } };
    CHECK(parseSavedTabs(serializeSavedTabs(odd), back) && back.tabs.size() == 4);
    for (auto& tab : back.tabs)
        CHECK(tab.address.empty());
    // An address too long to keep.
    odd.tabs = { { "https://a.test/" + std::string(kSavedAddressMax, 'x'), "x" } };
    CHECK(parseSavedTabs(serializeSavedTabs(odd), back) && back.tabs[0].address.empty());
    // A title is cut on a character boundary.
    std::string title(kSavedTitleMax - 1, 'a');
    title += "\xc3\xa9\xc3\xa9";
    CHECK(savedTitleCut(title).size() == kSavedTitleMax - 1);

    // Corrupt or missing: no tabs, and false when it isn't the format at all.
    CHECK(!parseSavedTabs("", back) && back.tabs.empty());
    CHECK(!parseSavedTabs("garbage\ntab\thttp://a.test/\tx\n", back) && back.tabs.empty());
    CHECK(!parseSavedTabs(std::string("\x00\xff\x01", 3), back));
    // Truncated mid-line still parses what's whole.
    CHECK(parseSavedTabs(std::string(savedTabsFormat()) + "\ntab\thttp://a.test/\tA\ntab\thtt", back) && back.tabs.size() == 2 && back.tabs[1].address.empty());
    // A current past the end goes to the first tab.
    CHECK(parseSavedTabs(std::string(savedTabsFormat()) + "\ncurrent\t5\nstart\n", back) && back.current == 0);
    // Only the header: no tabs, still true.
    CHECK(parseSavedTabs(std::string(savedTabsFormat()) + "\n", back) && back.tabs.empty());

    // A site address's user name and password never reach the file, and a sign-in page loses its query
    // and fragment, which hold tokens. Any other page keeps both so it comes back as it was.
    CHECK(savedTabAddress("https://me:secret@a.test/x?y=1#z") == "https://a.test/x?y=1#z");
    CHECK(savedTabAddress("https://accounts.a.test/o/oauth2/auth?code=abc&state=1#frag") == "https://accounts.a.test/o/oauth2/auth");
    CHECK(savedTabAddress("http://a.test/login?next=%2F") == "http://a.test/login");
    CHECK(savedTabAddress("https://a.test") == "https://a.test");
    CHECK(savedTabAddress("https://me@a.test?q=1") == "https://a.test?q=1");
    CHECK(savedTabAddress("not an address") == "not an address");
    // Any other page loses the query pairs that hold a credential, by decoded name, and a fragment
    // that names one.
    CHECK(savedTabAddress("https://a.test/p?a=1&access_token=zzz&b=2#top") == "https://a.test/p?a=1&b=2#top");
    CHECK(savedTabAddress("https://a.test/p?t%6Fken=zzz") == "https://a.test/p");
    CHECK(savedTabAddress("https://a.test/cb#access_token=zzz&state=1") == "https://a.test/cb");
    CHECK(savedTabAddress("https://a.test/app#/inbox?id_token=zzz") == "https://a.test/app");
    CHECK(savedTabAddress("https://a.test/app?q=cats#/inbox/3") == "https://a.test/app?q=cats#/inbox/3");
    {
        SavedTabs withToken;
        withToken.tabs.push_back({ "https://a.test/feed?access_token=zzz", "Feed" });
        CHECK(serializeSavedTabs(withToken).find("zzz") == std::string::npos);
    }

    // A long address comes back cut at its last ?, not as the start page, and the cut is counted.
    {
        SavedTabs longer;
        longer.tabs.push_back({ "https://a.test/x?" + std::string(kSavedAddressMax, 'q') + "?" + std::string(30, 'r'), "T" });
        int cut = 0;
        SavedTabs got;
        CHECK(parseSavedTabs(serializeSavedTabs(longer, &cut), got));
        CHECK(cut == 1 && got.tabs.size() == 1 && got.tabs[0].address == "https://a.test/x");
        longer.tabs[0].address = "https://a.test/" + std::string(kSavedAddressMax, 'p');
        cut = 0;
        CHECK(parseSavedTabs(serializeSavedTabs(longer, &cut), got) && cut == 0 && got.tabs[0].address.empty());
    }
    SavedTabs secret;
    secret.tabs = { { "https://me:secret@a.test/page?q=1", "A" }, { "https://a.test/signin?token=abc123", "B" } };
    std::string written = serializeSavedTabs(secret);
    CHECK(written.find("secret") == std::string::npos && written.find("abc123") == std::string::npos);
    CHECK(written.find("https://a.test/page?q=1") != std::string::npos && written.find("https://a.test/signin\t") != std::string::npos);

    // The clock writes once a change has waited out the gap.
    SavedTabsClock clock;
    CHECK(!clock.due(1000, 2000));
    clock.changed();
    CHECK(clock.due(1000, 2000));
    clock.wrote(1000);
    clock.changed();
    CHECK(!clock.due(2500, 2000) && clock.due(3000, 2000));
    clock.wrote(3000);
    CHECK(!clock.due(9000, 2000));

    if (failures) {
        std::printf("saved-tabs-test: %d failed\n", failures);
        return 1;
    }
    std::printf("saved-tabs-test: ok\n");
    return 0;
}
