// Mac checks of StartFavorite.h and StartPageIdentity.h with a model of the tab's history list: push
// on a load, replace on location.replace, Back and Forward move the index, and every address change
// reaches the tap rule. The start page and the other built-in pages are the shipped files, as
// data: addresses the way Browser.cpp makes them.
#include "../src/StartFavorite.h"
#include "../src/StartPageIdentity.h"

#include <cstdio>
#include <fstream>
#include <sstream>
#include <utility>
#include <vector>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

static std::string read(const char* path)
{
    std::ifstream file(path);
    std::stringstream text;
    text << file.rdbuf();
    return text.str();
}

static std::string base64(const std::string& bytes)
{
    static const char* digits = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t at = 0; at < bytes.size(); at += 3) {
        unsigned group = static_cast<unsigned char>(bytes[at]) << 16;
        if (at + 1 < bytes.size())
            group |= static_cast<unsigned char>(bytes[at + 1]) << 8;
        if (at + 2 < bytes.size())
            group |= static_cast<unsigned char>(bytes[at + 2]);
        out += digits[group >> 18 & 63];
        out += digits[group >> 12 & 63];
        out += at + 1 < bytes.size() ? digits[group >> 6 & 63] : '=';
        out += at + 2 < bytes.size() ? digits[group & 63] : '=';
    }
    return out;
}

static const std::string kData = "data:text/html;charset=utf-8;base64,";
static const std::string kStartHTML = read("start.html");
// The start page with a favorite written in, as Session::startPage does.
static const std::string kStart = kData + base64([] {
    std::string page = kStartHTML;
    size_t at = page.find("<!-- favorites -->");
    return at == std::string::npos ? page : page.replace(at, 18, "<a class=\"favorite\" href=\"#favorite-2\">Google</a>\n");
}());
static const std::string kAbout = kData + base64(read("about.html"));
static const std::string kShare = kData + base64(read("imageshare.html"));
static const std::string kPage = "https://www.google.com/";
// Browser.cpp's startPagePrefix.
static const std::string kPrefix = (kData + base64(kStartHTML)).substr(0, kData.size() + startPageIdentityChars(kStartHTML));

static bool isStart(const std::string& url)
{
    return !kPrefix.empty() && url.compare(0, kPrefix.size(), kPrefix) == 0;
}

// What the tab does around the engine's list, and the session's side of urlChanged.
struct Tab {
    std::vector<std::string> entries;
    size_t index { 0 };
    std::string address;
    int opened { -1 };

    void changed(const std::string& url)
    {
        int slot = startFavoriteTap(url, isStart(url), address, isStart(address));
        if (slot >= 0)
            opened = slot;
        address = url;
    }
    void load(const std::string& url)
    {
        if (!entries.empty())
            entries.erase(entries.begin() + index + 1, entries.end());
        entries.push_back(url);
        index = entries.size() - 1;
        changed(url);
    }
    // The favorite's link: the start entry takes the fragment and nothing is pushed.
    void tap(int slot, const std::string& target = kPage)
    {
        entries[index] = kStart + "#favorite-" + std::to_string(slot);
        changed(entries[index]);
        if (int open = std::exchange(opened, -1); open >= 0)
            load(target);
    }
    // The entry loads again and the start page's script takes its fragment off.
    void go(size_t to)
    {
        index = to;
        changed(entries[index]);
        if (isStart(entries[index]) && entries[index].find('#') != std::string::npos) {
            entries[index] = entries[index].substr(0, entries[index].find('#'));
            changed(entries[index]);
        }
    }
    bool canGoBack() const { return index > 0; }
    bool canGoForward() const { return index + 1 < entries.size(); }
    void back() { if (canGoBack()) go(index - 1); }
    void forward() { if (canGoForward()) go(index + 1); }
};

int main()
{
    CHECK(startFavoriteSlot(kStart + "#favorite-3") == 3);
    CHECK(startFavoriteSlot(kStart + "#favorite-12") == 12);
    CHECK(startFavoriteSlot(kStart) == -1);
    CHECK(startFavoriteSlot(kStart + "#favorite-") == -1);
    CHECK(startFavoriteSlot(kStart + "#other") == -1);

    // Start, navigate, back, forward, back, back.
    Tab tab;
    tab.load(kStart);
    CHECK(!tab.canGoBack());
    tab.tap(2);
    CHECK(tab.entries.size() == 2);
    CHECK(tab.address == kPage);
    CHECK(tab.canGoBack());
    tab.back();
    CHECK(tab.address == kStart);
    CHECK(tab.opened == -1);
    CHECK(tab.canGoForward());
    tab.forward();
    CHECK(tab.address == kPage);
    CHECK(!tab.canGoForward());
    tab.back();
    CHECK(tab.address == kStart);
    // Back from the start page has nothing to go to.
    CHECK(!tab.canGoBack());
    tab.back();
    CHECK(tab.address == kStart);
    CHECK(tab.index == 0);

    // The favorite opens again from the start page it came back to, and the list doesn't grow.
    tab.tap(2);
    CHECK(tab.address == kPage);
    CHECK(tab.entries.size() == 2);

    // A page typed in from the start page has the start page behind it.
    Tab typed;
    typed.load(kStart);
    typed.load(kPage);
    CHECK(typed.canGoBack());
    typed.back();
    CHECK(typed.address == kStart);
    CHECK(!typed.canGoBack());

    // Coming back to an entry that still carries the fragment doesn't open the favorite.
    Tab stale;
    stale.entries = { kStart + "#favorite-1", kPage };
    stale.index = 1;
    stale.address = kPage;
    stale.changed(stale.entries[0]);
    CHECK(stale.opened == -1);

    // The built-in pages are favorites too: start, About, back, forward, back, back.
    for (const std::string& target : { kAbout, kShare }) {
        Tab built;
        built.load(kStart);
        built.tap(5, target);
        CHECK(built.entries.size() == 2);
        CHECK(built.address == target);
        CHECK(built.canGoBack());
        built.back();
        CHECK(built.address == kStart);
        CHECK(built.opened == -1);
        CHECK(built.entries.size() == 2);
        CHECK(!built.canGoBack());
        CHECK(built.canGoForward());
        built.forward();
        CHECK(built.address == target);
        CHECK(!built.canGoForward());
        built.back();
        CHECK(built.address == kStart);
        CHECK(built.opened == -1);
        built.back();
        CHECK(built.address == kStart);
        CHECK(built.index == 0);
        // And the same favorite opens again from the start page it came back to.
        built.tap(5, target);
        CHECK(built.address == target);
        CHECK(built.entries.size() == 2);
    }

    // A page opened from About has About behind it, and About has the start page.
    Tab onward;
    onward.load(kStart);
    onward.tap(5, kAbout);
    onward.load(kPage);
    onward.back();
    CHECK(onward.address == kAbout);
    CHECK(onward.opened == -1);
    onward.back();
    CHECK(onward.address == kStart);
    CHECK(onward.opened == -1);

    // The start page's address, and no other built-in page's, is the start page.
    CHECK(isStart(kStart));
    CHECK(isStart(kData + base64(kStartHTML)));
    CHECK(!isStart(kAbout));
    CHECK(!isStart(kShare));
    CHECK(!isStart(kPage));
    CHECK(!isStart("biscottiweb:about"));
    CHECK(startPageIdentityBytes(kStartHTML) % 3 == 0);
    CHECK(startPageIdentityBytes("<html>") == 0);

    // The Manual button.
    const std::string start = kData + base64(kStartHTML);
    CHECK(startManualTap(start + "#manual", isStart(start + "#manual"), start, isStart(start)));
    CHECK(!startManualTap(start + "#manual", true, start + "#manual", true));
    CHECK(!startManualTap(start + "#favorite-2", true, start, true));
    CHECK(!startManualTap("https://example.com/#manual", false, start, true));
    CHECK(std::string(kStartHTML).find("location.replace(\"#manual\")") != std::string::npos);

    // The pieces in the shipped files that make the model true.
    std::string html = kStartHTML;
    CHECK(read("src/Browser.cpp").find("startPageIdentityChars(startHTML)") != std::string::npos);
    CHECK(html.find("if (location.hash)") != std::string::npos);
    CHECK(html.find("history.replaceState(null, \"\", location.href.split(\"#\")[0])") != std::string::npos);
    CHECK(read("src/Browser.cpp").find("onclick=\\\"location.replace(this.hash);return false\\\"") != std::string::npos);

    if (failures) {
        std::printf("start-history-test: %d failed\n", failures);
        return 1;
    }
    std::printf("start-history-test: all passed\n");
    return 0;
}
