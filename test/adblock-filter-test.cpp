// The engine's ad filter parser on the Mac, over lists written here: what a page on a host gets
// blocked, the same call the engine makes for each request, then the parse time, heap and cache
// size for a made-up list of 60,000 rules. Needs ../../webkit/src from make fetch, so it isn't in
// unit-test.

#include "ABPFilterParser.h"
#include "AdListUpdate.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#if defined(__APPLE__)
#include <malloc/malloc.h>
#endif

static int failures = 0;
#define CHECK(condition)                                                     \
    do {                                                                     \
        if (!(condition)) {                                                  \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                      \
        }                                                                    \
    } while (0)

// Whether a page on host has url blocked.
static bool blocked(ABP::ABPFilterParser& filter, const char* url, const char* host)
{
    return filter.matches(url, ABP::FONoFilterOption, host);
}

static void rules()
{
    ABP::ABPFilterParser filter;
    filter.parse("[Adblock Plus 2.0]\n"
                 "! A comment\n"
                 "||ads.example^\n"
                 "/banner/*/img^\n"
                 "/promo/*/img\n"
                 "&adtype=\n"
                 "@@||ads.example/allowed/\n"
                 "||tracker.example^$third-party\n"
                 "||only-on-news.example^$domain=news.example\n"
                 "||scripts.example^$script\n"
                 "news.example##.ad-box\n");
    CHECK(blocked(filter, "https://ads.example/x.js", "news.example"));
    CHECK(blocked(filter, "https://sub.ads.example/x.js", "news.example"));
    CHECK(!blocked(filter, "https://notads.example/x.js", "news.example"));
    CHECK(blocked(filter, "https://cdn.example/promo/foo/img.png", "news.example"));
    // A ^ after a * part never matches in this parser.
    CHECK(!blocked(filter, "https://cdn.example/banner/foo/img.png", "news.example"));
    CHECK(blocked(filter, "https://cdn.example/a?x=1&adtype=2", "news.example"));
    CHECK(!blocked(filter, "https://cdn.example/a?x=1", "news.example"));
    // The exception wins over ||ads.example^.
    CHECK(!blocked(filter, "https://ads.example/allowed/x.js", "news.example"));
    // Third-party: blocked on another site's page, not on its own.
    CHECK(blocked(filter, "https://tracker.example/t.gif", "news.example"));
    CHECK(!blocked(filter, "https://tracker.example/t.gif", "tracker.example"));
    // Third-party goes by the whole host, with no public suffix list, so a www. page counts its own
    // bare domain as another site.
    CHECK(blocked(filter, "https://tracker.example/t.gif", "www.tracker.example"));
    // $domain= limits a rule to pages on that site.
    CHECK(blocked(filter, "https://only-on-news.example/a.js", "news.example"));
    CHECK(!blocked(filter, "https://only-on-news.example/a.js", "blog.example"));
    // The engine passes no request type, so a rule with one never matches.
    CHECK(!blocked(filter, "https://scripts.example/a.js", "news.example"));
    // Element hiding isn't request filtering.
    CHECK(!blocked(filter, "https://news.example/", "news.example"));
}

// Junk where a list should be: nothing gets blocked and nothing crashes.
static void junk()
{
    ABP::ABPFilterParser filter;
    std::string text;
    for (int i = 0; i < 2000; ++i)
        text += static_cast<char>(1 + (i * 37) % 255);
    filter.parse(text.c_str());
    int count = 0;
    for (const char* url : { "https://www.example.com/", "https://cdn.example.org/a.js" })
        count += blocked(filter, url, "www.example.com");
    printf("adblock-filter-test: junk list blocks %d of 2 plain URLs\n", count);

    ABP::ABPFilterParser empty;
    empty.parse("");
    CHECK(!blocked(empty, "https://ads.example/x.js", "news.example"));
}

static size_t heapInUse()
{
#if defined(__APPLE__)
    malloc_statistics_t stats;
    malloc_zone_statistics(nullptr, &stats);
    return stats.size_in_use;
#else
    return 0;
#endif
}

static std::string randomText(int length)
{
    std::string out;
    for (int i = 0; i < length; ++i)
        out += "abcdefghijklmnopqrstuvwxyz0123456789-"[rand() % 37];
    return out;
}

// A list shaped like EasyList: mostly host rules, some with $third-party, path rules, exceptions
// and element hiding.
static void timing(int count)
{
    srand(1);
    std::string list = "[Adblock Plus 2.0]\n";
    for (int i = 0; i < count; ++i) {
        int kind = rand() % 100;
        std::string host = randomText(6 + rand() % 10) + (i % 3 ? ".com" : ".net");
        if (kind < 55)
            list += "||" + host + "^\n";
        else if (kind < 65)
            list += "||" + host + "^$third-party\n";
        else if (kind < 78)
            list += "/" + randomText(4 + rand() % 6) + "/" + randomText(3 + rand() % 5) + "_*.\n";
        else if (kind < 83)
            list += "@@||" + host + "/" + randomText(5) + "^$script\n";
        else if (kind < 93)
            list += "##." + randomText(8) + "\n";
        else
            list += host + "##div[id^=\"" + randomText(6) + "\"]\n";
    }
    using Clock = std::chrono::steady_clock;
    auto since = [](Clock::time_point start) { return std::chrono::duration<double, std::milli>(Clock::now() - start).count(); };

    size_t before = heapInUse();
    auto start = Clock::now();
    auto* filter = new ABP::ABPFilterParser;
    filter->parse(list.c_str());
    double parseMs = since(start);
    size_t parsedHeap = heapInUse() - before;
    int size = 0;
    start = Clock::now();
    char* serialized = filter->serialize(&size, false);
    double serializeMs = since(start);
    delete filter;

    before = heapInUse();
    char* copy = new char[size + 1];
    std::copy(serialized, serialized + size, copy);
    copy[size] = 0;
    start = Clock::now();
    auto* loaded = new ABP::ABPFilterParser;
    loaded->deserialize(copy);
    double loadMs = since(start);
    size_t loadedHeap = heapInUse() - before;

    start = Clock::now();
    for (int i = 0; i < 3000; ++i)
        blocked(*loaded, i % 2 ? "https://www.example.com/style.css" : "https://cdn.example.org/a/b.js?x=1", "www.example.com");
    double matchUs = since(start) * 1000 / 3000;
    printf("adblock-filter-test: %d rules, %zu KiB of list: parse %.0f ms, heap %zu KiB; serialize %.0f ms, cache %d KiB; "
           "load from the cache %.1f ms, heap %zu KiB with the buffer; %.2f us a request\n",
        count, list.size() / 1024, parseMs, parsedHeap / 1024, serializeMs, size / 1024, loadMs, loadedHeap / 1024, matchUs);
    delete loaded;
    delete[] copy;
    delete[] serialized;
}

// The heap EasyList and EasyPrivacy may take once parsed, with their element hiding rules out. The
// Mac's 64-bit pointers make this more than the console's.
constexpr size_t kRealListsHeapBound = 24 * 1024 * 1024;

// LISTS=dir: the real easylist.txt and easyprivacy.txt in dir, as Biscotti Web keeps them, parsed
// together, a few of their rules checked, and the heap held to the bound.
static void realLists(const char* dir)
{
    std::string joined;
    unsigned kept = 0, dropped = 0;
    for (const char* name : { "easylist", "easyprivacy" }) {
        std::ifstream file(std::string(dir) + "/" + name + ".txt");
        std::stringstream text;
        text << file.rdbuf();
        CHECK(BiscottiWeb::startsLikeAdList(text.str()));
        BiscottiWeb::AdListHeader header;
        unsigned out = 0;
        joined += BiscottiWeb::networkRulesOnly(text.str(), header, out);
        kept += header.rules;
        dropped += out;
    }
    CHECK(joined.size() < 4 * 1024 * 1024);
    using Clock = std::chrono::steady_clock;
    size_t before = heapInUse();
    auto start = Clock::now();
    auto* filter = new ABP::ABPFilterParser;
    filter->parse(joined.c_str());
    double parseMs = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    size_t heap = heapInUse() - before;
    printf("adblock-filter-test: the real lists, %u rules kept, %u element hiding rules dropped, %zu KiB: parse %.0f ms, heap %zu KiB of at most %zu\n",
        kept, dropped, joined.size() / 1024, parseMs, heap / 1024, kRealListsHeapBound / 1024);
    CHECK(heap < kRealListsHeapBound);
    // EasyList's ||adnxs.com^, ||adpmbexo.com^ and /popunder/in/click/*, EasyPrivacy's
    // ||scorecardresearch.com^$third-party.
    CHECK(blocked(*filter, "https://ib.adnxs.com/ut/v3", "news.example"));
    CHECK(blocked(*filter, "https://adpmbexo.com/tag.js", "news.example"));
    CHECK(blocked(*filter, "https://cdn.example.net/popunder/in/click/1", "news.example"));
    CHECK(blocked(*filter, "https://sb.scorecardresearch.com/beacon.js", "news.example"));
    // Plain page parts, and EasyList's exception @@||adap.tv/redir/javascript/vpaid.js.
    CHECK(!blocked(*filter, "https://www.example.com/style.css", "www.example.com"));
    CHECK(!blocked(*filter, "https://news.example/images/photo.jpg", "news.example"));
    CHECK(!blocked(*filter, "https://adap.tv/redir/javascript/vpaid.js", "news.example"));
    delete filter;
}

int main(int argc, char** argv)
{
    rules();
    junk();
    timing(argc > 1 ? atoi(argv[1]) : 60000);
    if (const char* lists = getenv("LISTS"); lists && *lists)
        realLists(lists);
    if (failures) {
        fprintf(stderr, "adblock-filter-test: %d failed\n", failures);
        return 1;
    }
    printf("adblock-filter-test: ok\n");
    return 0;
}
