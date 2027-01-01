// Mac checks of History.h and HistoryModel.h: which addresses are kept and how, adding, de-duplicating,
// the limit, the file's round trip and a damaged file, the day grouping and the list's layout.
#include "../src/OwnText.h"

#include "StockMessages.h"

#include "../src/History.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>
#include <wiiucompat.h>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

#define CHECK_EQ(actual, expected)                                                                                         \
    do {                                                                                                                   \
        std::string a = (actual);                                                                                          \
        std::string e = (expected);                                                                                        \
        if (a != e) {                                                                                                      \
            std::printf("%s:%d: failed: %s\n  got:      %s\n  expected: %s\n", __FILE__, __LINE__, #actual, a.c_str(), e.c_str()); \
            ++failures;                                                                                                    \
        }                                                                                                                  \
    } while (0)

extern "C" void wiiu_writer_call(void (*work)(void*), void* context)
{
    work(context);
}

extern "C" int wiiu_save_file(const char* path, const void* data, size_t length)
{
    FILE* file = fopen(path, "wb");
    if (!file)
        return -1;
    bool written = fwrite(data, 1, length, file) == length;
    return !fclose(file) && written ? 0 : -1;
}

extern "C" void wiiu_writer_remove(const char* path)
{
    unlink(path);
}

extern "C" int wiiu_recover_file(const char*)
{
    return 0;
}

static void writeText(const std::string& path, const std::string& text)
{
    FILE* file = fopen(path.c_str(), "wb");
    fwrite(text.data(), 1, text.size(), file);
    fclose(file);
}

static void storedUrls()
{
    CHECK_EQ(historyStoredUrl("https://example.com/a/b"), "https://example.com/a/b");
    CHECK_EQ(historyStoredUrl("http://Example.COM:8080/x?y=1"), "http://Example.COM:8080/x?y=1");
    // Only web pages.
    CHECK_EQ(historyStoredUrl("about:blank"), "");
    CHECK_EQ(historyStoredUrl("data:text/html,hi"), "");
    CHECK_EQ(historyStoredUrl("file:///vol/content/start.html"), "");
    CHECK_EQ(historyStoredUrl("javascript:alert(1)"), "");
    CHECK_EQ(historyStoredUrl("https://"), "");
    CHECK_EQ(historyStoredUrl(""), "");
    // A user name and password in the address go.
    CHECK_EQ(historyStoredUrl("https://me:hunter2@example.com/private"), "https://example.com/private");
    // A sign-in page loses its query and fragment, by host or by path.
    CHECK_EQ(historyStoredUrl("https://accounts.google.com/signin/v2?continue=x&token=abc#frag"), "https://accounts.google.com/signin/v2");
    CHECK_EQ(historyStoredUrl("https://login.live.com/oauth20_authorize.srf?client_id=1&state=2"), "https://login.live.com/oauth20_authorize.srf");
    CHECK_EQ(historyStoredUrl("https://example.com/user/login?next=/home&password=x"), "https://example.com/user/login");
    CHECK_EQ(historyStoredUrl("https://example.com/wp-login.php?redirect_to=a"), "https://example.com/wp-login.php");
    CHECK_EQ(historyStoredUrl("https://example.com/sso/start?x=1"), "https://example.com/sso/start");
    CHECK(historySignInPage("https://id.example.com/"));
    CHECK(!historySignInPage("https://example.com/idea"));
    CHECK(!historySignInPage("https://example.com/authors/jane"));
    // Elsewhere only the parameters that hold a credential go.
    CHECK_EQ(historyStoredUrl("https://example.com/p?a=1&access_token=zzz&b=2"), "https://example.com/p?a=1&b=2");
    CHECK_EQ(historyStoredUrl("https://example.com/p?accessToken=zzz&b=2&refresh-token=y&api_key=x&csrf_token=w"), "https://example.com/p?b=2");
    CHECK_EQ(historyStoredUrl("https://example.com/p?token=zzz"), "https://example.com/p");
    CHECK_EQ(historyStoredUrl("https://example.com/p?Code=1&q=cats"), "https://example.com/p?q=cats");
    // A name written with %XX escapes or + is read decoded.
    CHECK_EQ(historyStoredUrl("https://example.com/p?t%6Fken=zzz&q=1"), "https://example.com/p?q=1");
    CHECK_EQ(historyStoredUrl("https://example.com/p?ACCESS%5FTOKEN=zzz"), "https://example.com/p");
    CHECK_EQ(historyStoredUrl("https://example.com/p?q=a%20b&100%25=1"), "https://example.com/p?q=a%20b&100%25=1");
    // A fragment stays when it's a route and goes when it's anything else.
    CHECK_EQ(historyStoredUrl("https://example.com/app#/inbox/3"), "https://example.com/app#/inbox/3");
    CHECK_EQ(historyStoredUrl("https://example.com/app#!/inbox"), "https://example.com/app#!/inbox");
    CHECK_EQ(historyStoredUrl("https://example.com/cb#access_token=abc"), "https://example.com/cb");
    CHECK_EQ(historyStoredUrl("https://example.com/cb#/x?access_token=abc"), "https://example.com/cb");
    CHECK_EQ(historyStoredUrl("https://example.com/page#section"), "https://example.com/page");
    // An address too long to keep isn't.
    CHECK_EQ(historyStoredUrl("https://example.com/" + std::string(kHistoryUrlMax, 'a')), "");
    // A page with no path.
    CHECK_EQ(historyStoredUrl("https://example.com"), "https://example.com");
    CHECK_EQ(historyStoredUrl("https://example.com?q=1"), "https://example.com?q=1");
}

// What a page prints keeps its text and loses the values of credential-named pairs.
static void cutSecretValues()
{
    CHECK_EQ(historyCutSecretValues("?access_token=abc&state=1"), "?access_token=...&state=1");
    CHECK_EQ(historyCutSecretValues("idToken=abc state=1"), "idToken=... state=1");
    CHECK_EQ(historyCutSecretValues("search: ?q=cats&t%6Fken=abc"), "search: ?q=cats&t%6Fken=...");
    CHECK_EQ(historyCutSecretValues("code=123 sid=x; page=2"), "code=... sid=...; page=2");
    CHECK_EQ(historyCutSecretValues("token: abc"), "token: abc");
    CHECK_EQ(historyCutSecretValues("decode=1 mytoken=2"), "decode=1 mytoken=2");
    CHECK_EQ(historyCutSecretValues("x=1, password='hunter2'"), "x=1, password=...");
    CHECK_EQ(historyCutSecretValues("key=\"a b\" next"), "key=... next");
    CHECK_EQ(historyCutSecretValues("pass='open"), "pass=...");
    CHECK_EQ(historyCutSecretValues(""), "");
}

static void adding()
{
    History history("/nonexistent");
    CHECK(history.add("https://a.example/", "A", 100));
    CHECK(history.add("https://b.example/", "B", 200));
    CHECK(history.entries().size() == 2);
    CHECK_EQ(history.entries()[0].url, "https://b.example/");
    // The same page again moves to the top with the new time, and an empty title keeps the old one.
    CHECK(history.add("https://a.example/", "", 300));
    CHECK(history.entries().size() == 2);
    CHECK_EQ(history.entries()[0].url, "https://a.example/");
    CHECK_EQ(history.entries()[0].title, "A");
    CHECK(history.entries()[0].time == 300);
    CHECK(history.add("https://a.example/", "A2", 400));
    CHECK_EQ(history.entries()[0].title, "A2");
    // Two addresses that differ only in a secret are one page.
    CHECK(history.add("https://c.example/p?token=1", "C", 500));
    CHECK(history.add("https://c.example/p?token=2", "C", 600));
    CHECK(history.entries().size() == 3);
    // Not kept.
    CHECK(!history.add("about:blank", "x", 700));
    CHECK(history.entries().size() == 3);
    CHECK(history.find("https://b.example/") == 2);
    CHECK(history.find("https://nope.example/") == -1);
    history.remove(0);
    CHECK(history.entries().size() == 2);
    history.remove(9);
    CHECK(history.entries().size() == 2);
    history.clear();
    CHECK(history.entries().empty());
    // A long title is cut on a character boundary.
    std::string title;
    while (title.size() < kHistoryTitleMax + 20)
        title += "\xc3\xa9";
    history.add("https://d.example/", title, 1);
    CHECK(history.entries()[0].title.size() <= kHistoryTitleMax);
    CHECK(history.entries()[0].title.size() % 2 == 0);
}

static void limit()
{
    History history("/nonexistent");
    for (size_t at = 0; at < kHistoryMax + 25; ++at)
        history.add("https://example.com/" + std::to_string(at), "t", static_cast<int64_t>(at));
    CHECK(history.entries().size() == kHistoryMax);
    CHECK_EQ(history.entries()[0].url, "https://example.com/" + std::to_string(kHistoryMax + 24));
    // The oldest were the ones dropped.
    CHECK(history.find("https://example.com/0") == -1);
    CHECK(history.find("https://example.com/24") == -1);
    CHECK(history.find("https://example.com/25") >= 0);
    // A page seen again at the limit doesn't push another out.
    CHECK(history.add("https://example.com/25", "t", 9999));
    CHECK(history.entries().size() == kHistoryMax);
    CHECK(history.find("https://example.com/26") >= 0);
}

static void files()
{
    char pattern[] = "/tmp/biscottiweb-history-XXXXXX";
    std::string folder = mkdtemp(pattern);
    {
        History history(folder);
        CHECK(!history.load());
        history.add("https://a.example/one", "Tab\tand \\ and\nnewline", 1000);
        history.add("https://b.example/two?q=1", "B", 2000);
        history.add("https://c.example/", "", 3000);
        CHECK(history.save());
    }
    {
        History history(folder);
        CHECK(history.load());
        CHECK(history.entries().size() == 3);
        CHECK_EQ(history.entries()[0].url, "https://c.example/");
        CHECK(history.entries()[0].time == 3000);
        CHECK_EQ(history.entries()[1].url, "https://b.example/two?q=1");
        CHECK_EQ(history.entries()[2].title, "Tab\tand \\ and\nnewline");
        CHECK(history.entries()[2].time == 1000);
    }
    std::string path = folder + "/history.txt";
    // A file in another format, an empty one and one with damaged lines.
    writeText(path, "something else\n1\thttps://a.example/\tA\n");
    {
        History history(folder);
        CHECK(!history.load());
        CHECK(history.entries().empty());
    }
    writeText(path, "");
    {
        History history(folder);
        CHECK(!history.load());
        CHECK(history.entries().empty());
    }
    writeText(path, std::string("Biscotti Web history 1\n") + "no tabs at all\n" + "abc\thttps://a.example/\tbad time\n" + "-5\thttps://neg.example/\tneg\n"
            + "10\t\tno address\n" + "20\thttps://ok.example/\tOK\n" + "30\thttps://ok.example/\tduplicate\n" + "40\thttps://last.example/\t\n"
            + "50\thttps://partial.example/");
    {
        History history(folder);
        CHECK(history.load());
        CHECK(history.entries().size() == 2);
        CHECK_EQ(history.entries()[0].url, "https://ok.example/");
        CHECK_EQ(history.entries()[0].title, "OK");
        CHECK_EQ(history.entries()[1].url, "https://last.example/");
        CHECK(history.entries()[1].title.empty());
    }
    // Binary junk doesn't crash.
    writeText(path, std::string("Biscotti Web history 1\n") + std::string(5000, '\x01') + "\n\xff\xfe\t\t\n");
    {
        History history(folder);
        history.load();
    }
    // More lines than the limit are read up to it.
    std::string big = "Biscotti Web history 1\n";
    for (size_t at = 0; at < kHistoryMax + 10; ++at)
        big += std::to_string(at + 1) + "\thttps://example.com/" + std::to_string(at) + "\tt\n";
    writeText(path, big);
    {
        History history(folder);
        CHECK(history.load());
        CHECK(history.entries().size() == kHistoryMax);
    }
    unlink(path.c_str());
    rmdir(folder.c_str());
}

static void grouping()
{
    const int zone = -300;
    // 2012-08-25 14:30 local, a Saturday, with the zone five hours behind UTC.
    int64_t now = 1345923000 + 0;
    int64_t day = historyDay(now, zone);
    int64_t startOfToday = day * 86400 - zone * 60;
    std::vector<HistoryEntry> entries {
        { "https://a.example/", "A", now },
        { "https://b.example/", "B", startOfToday + 10 },
        { "https://c.example/", "C", startOfToday - 10 },
        { "https://d.example/", "D", startOfToday - 86400 - 10 },
        { "https://e.example/", "E", startOfToday - 86400 * 4 - 50 },
        { "https://f.example/", "F", startOfToday - 86400 * 4 - 80 },
    };
    auto rows = historyRows(entries, now, zone, StartClockFormat::fromPack(true));
    CHECK(rows.size() == 10);
    CHECK(rows[0].heading && rows[0].label == ownText("Own_History_Today"));
    CHECK(!rows[1].heading && rows[1].entry == 0);
    CHECK_EQ(rows[1].label, "A");
    CHECK_EQ(rows[1].url, "https://a.example/");
    CHECK(!rows[2].heading && rows[2].entry == 1);
    CHECK(rows[3].heading && rows[3].label == ownText("Own_History_Yesterday"));
    CHECK(rows[4].entry == 2);
    // Two days ago and five days ago, as dates, with Saturday the 25th as today.
    CHECK(rows[5].heading);
    CHECK_EQ(rows[5].label, "08/23/2012");
    CHECK(rows[6].entry == 3);
    // Two entries on one earlier day share a heading.
    CHECK(rows[7].heading);
    CHECK_EQ(rows[7].label, "08/20/2012");
    CHECK(rows[8].entry == 4);
    CHECK(rows[9].entry == 5);
    CHECK(historyRows({ }, now, zone, StartClockFormat::fromPack(true)).empty());
    // The same day, by the zone: five minutes before local midnight is still yesterday's day.
    CHECK(historyDay(startOfToday - 1, zone) == day - 1);
    CHECK(historyDay(startOfToday, zone) == day);
    // The date is written in the pack's format.
    int64_t old = day - 10;
    StartClockFormat us = StartClockFormat::fromPack(true);
    CHECK_EQ(historyDayLabel(old, day, us), "08/15/2012");
    StartClockFormat german = us;
    german.date = "%0d.%0M.%Y";
    CHECK_EQ(historyDayLabel(old, day, german), "15.08.2012");
    // A day ahead of the clock reads as a date.
    CHECK(historyDayLabel(day + 1, day, us) != ownText("Own_History_Today"));
    // An entry before 1970.
    CHECK(historyDay(-1, 0) == -1);
    CHECK(historyDay(-86400, 0) == -1);
    CHECK(historyDay(-86401, 0) == -2);
}

static void layout()
{
    std::vector<HistoryRow> rows { { true, -1, ownText("Own_History_Today"), "" }, { false, 0, "A", "u" }, { false, 1, "B", "u" }, { true, -1, ownText("Own_History_Yesterday"), "" }, { false, 2, "C", "u" } };
    auto laid = historyLayout(rows);
    CHECK(laid.top.size() == 5);
    CHECK(laid.top[0] == 0);
    CHECK(laid.top[1] == kHistoryHeadingHeight);
    CHECK(laid.top[2] == kHistoryHeadingHeight + kHistoryRowHeight);
    CHECK(laid.height == 2 * kHistoryHeadingHeight + 3 * kHistoryRowHeight);
    CHECK(historyRowAt(laid, 0) == 0);
    CHECK(historyRowAt(laid, kHistoryHeadingHeight - 1) == 0);
    CHECK(historyRowAt(laid, kHistoryHeadingHeight) == 1);
    CHECK(historyRowAt(laid, laid.height - 1) == 4);
    CHECK(historyRowAt(laid, laid.height) == -1);
    CHECK(historyRowAt(laid, -1) == -1);
    CHECK(historyRowAt({ }, 0) == -1);
    // Stepping skips the headings.
    CHECK(historyStep(rows, 1, 1) == 2);
    CHECK(historyStep(rows, 2, 1) == 4);
    CHECK(historyStep(rows, 4, 1) == -1);
    CHECK(historyStep(rows, 4, -1) == 2);
    CHECK(historyStep(rows, 1, -1) == -1);
    CHECK(historyStep(rows, -1, 1) == 1);
    // Scrolling to a row shows it whole and stays inside the list.
    CHECK(historyScrollTo(laid, rows, 1, 0, 200) == 0);
    CHECK(historyScrollTo(laid, rows, 4, 0, 200) == laid.height - 200);
    CHECK(historyScrollTo(laid, rows, 1, 150, 200) == laid.top[1]);
    CHECK(historyScrollTo(laid, rows, 2, 0, 1000) == 0);
    CHECK(historyScrollTo(laid, rows, 9, 7, 200) == 7);
}

static void titles()
{
    CHECK_EQ(historyTitle({ "https://a.example/x", "Name", 0 }), "Name");
    CHECK_EQ(historyTitle({ "https://a.example/x", "", 0 }), "a.example");
}

static void errorPages()
{
    CHECK(historyErrorTitle(errorCodeText(1006)));
    CHECK(historyErrorTitle(errorCodeText(2404)));
    CHECK(!historyErrorTitle("") && !historyErrorTitle("Home") && !historyErrorTitle("About Error Code: 112-1"));
}

int main()
{
    if (!loadStockMessages())
        return 0;
    errorPages();
    storedUrls();
    cutSecretValues();
    adding();
    limit();
    files();
    grouping();
    layout();
    titles();
    if (failures) {
        std::printf("%d failed\n", failures);
        return 1;
    }
    std::printf("history-test: ok\n");
    return 0;
}
