// AdListUpdate.h and AdListDownload.cpp on the Mac or Linux, no network: the downloader against a
// small HTTP server on 127.0.0.1 for a list, a 304, a redirect, a timeout, a cut-off body, one over
// the size cap and one that isn't a list, each failure keeping the old list; then the status line,
// lists.txt, the network-only filter and what turning Block Ads on does.

#include "../src/OwnText.h"

#include "AdBlock.h"
#include "AdListDownload.h"

#include <arpa/inet.h>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <netinet/in.h>
#include <string>
#include <sys/socket.h>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>

using namespace BiscottiWeb;

static int failures = 0;
#define CHECK(x)                                                         \
    do {                                                                 \
        if (!(x)) {                                                      \
            fprintf(stderr, "%s:%d: failed: %s\n", __FILE__, __LINE__, #x); \
            ++failures;                                                  \
        }                                                                \
    } while (0)

static const char* const kList = "[Adblock Plus 2.0]\n"
                                 "! Version: 202610060513\n"
                                 "! Title: EasyList\n"
                                 "! Expires: 2 days (update frequency)\n"
                                 "! Licence: https://easylist.to/pages/licence.html\n"
                                 "||ads.example^\n"
                                 "! A comment in the middle\n"
                                 "/banner/*/ad_\n"
                                 "##.ad-box\n"
                                 "example.com#@#.sponsor\n"
                                 "news.example#?#div:-abp-has(.ad)\n"
                                 "@@||ads.example/ok.js^$script\n";

// What the server sends for one connection.
struct Answer {
    std::string head;
    std::string body;
    // Close after this many bytes of body, or -1 for all of it.
    long cut { -1 };
    // Wait this long before answering.
    int delayMs { 0 };
};

static std::string lastRequest;

static void serveOnce(int listener, Answer answer)
{
    int client = accept(listener, nullptr, nullptr);
    if (client < 0)
        return;
    char buffer[4096];
    std::string request;
    while (request.find("\r\n\r\n") == std::string::npos) {
        ssize_t got = recv(client, buffer, sizeof(buffer), 0);
        if (got <= 0)
            break;
        request.append(buffer, static_cast<size_t>(got));
    }
    lastRequest = request;
    if (answer.delayMs)
        usleep(answer.delayMs * 1000);
    std::string out = answer.head + answer.body.substr(0, answer.cut < 0 ? std::string::npos : static_cast<size_t>(answer.cut));
    send(client, out.data(), out.size(), 0);
    shutdown(client, SHUT_WR);
    while (recv(client, buffer, sizeof(buffer), 0) > 0) { }
    close(client);
}

struct Server {
    int listener { -1 };
    int port { 0 };
    std::thread thread;
    explicit Server(std::vector<Answer> answers)
    {
        listener = socket(AF_INET, SOCK_STREAM, 0);
        int yes = 1;
        setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof(yes));
        sockaddr_in address { };
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        bind(listener, reinterpret_cast<sockaddr*>(&address), sizeof(address));
        listen(listener, 4);
        socklen_t length = sizeof(address);
        getsockname(listener, reinterpret_cast<sockaddr*>(&address), &length);
        port = ntohs(address.sin_port);
        thread = std::thread([this, answers] {
            for (const auto& answer : answers)
                serveOnce(listener, answer);
        });
    }
    ~Server()
    {
        thread.join();
        close(listener);
    }
    std::string url(const char* path = "/easylist.txt") const { return "http://127.0.0.1:" + std::to_string(port) + path; }
};

static Answer ok(const std::string& body, const std::string& extra = "")
{
    return { "HTTP/1.1 200 OK\r\nContent-Type: text/plain\r\nContent-Length: " + std::to_string(body.size()) + "\r\n" + extra
            + "Connection: close\r\n\r\n",
        body };
}

static std::string readAll(const std::string& path)
{
    std::string out;
    FILE* file = fopen(path.c_str(), "rb");
    if (!file)
        return out;
    char buffer[4096];
    size_t got;
    while ((got = fread(buffer, 1, sizeof(buffer), file)) > 0)
        out.append(buffer, got);
    fclose(file);
    return out;
}

// What wiiu_save_file does: path.new written whole, then put over path.
static bool save(const std::string& path, const std::string& data)
{
    std::string temp = path + ".new";
    FILE* file = fopen(temp.c_str(), "wb");
    if (!file)
        return false;
    bool ok = fwrite(data.data(), 1, data.size(), file) == data.size();
    ok = !fclose(file) && ok;
    if (!ok) {
        unlink(temp.c_str());
        return false;
    }
    unlink(path.c_str());
    return !rename(temp.c_str(), path.c_str());
}

static AdListFetchOptions options()
{
    AdListFetchOptions options;
    options.connectSeconds = 2;
    options.stallSeconds = 1;
    options.totalSeconds = 3;
    options.save = save;
    return options;
}

static void downloads(const std::string& folder)
{
    std::atomic<bool> stop { false };
    std::atomic<uint64_t> received { 0 }, total { 0 };
    std::string path = folder + "/easylist.txt";
    AdListMeta first;
    {
        Server server({ ok(kList, "ETag: W/\"abc\"\r\nLast-Modified: Tue, 06 Oct 2026 05:14:11 GMT\r\n") });
        auto outcome = fetchAdList(options(), kEasyList, server.url(), folder, nullptr, 1000, stop, received, total);
        CHECK(outcome.result == AdListResult::Updated);
        CHECK(outcome.meta.etag == "W/\"abc\"");
        CHECK(outcome.meta.lastModified == "Tue, 06 Oct 2026 05:14:11 GMT");
        CHECK(outcome.meta.expires == 2 * 24 * 3600);
        CHECK(outcome.meta.rules == 3);
        CHECK(outcome.dropped == 3);
        CHECK(outcome.meta.title == "EasyList");
        CHECK(received == strlen(kList));
        CHECK(total == strlen(kList));
        std::string kept = readAll(path);
        CHECK(kept.find("||ads.example^") != std::string::npos);
        CHECK(kept.find("##.ad-box") == std::string::npos);
        CHECK(kept.find("A comment in the middle") == std::string::npos);
        CHECK(kept.find("! Licence: https://easylist.to/pages/licence.html") != std::string::npos);
        first = outcome.meta;
    }
    std::string good = readAll(path);
    {
        Server server({ Answer { "HTTP/1.1 304 Not Modified\r\nETag: W/\"abc\"\r\nConnection: close\r\n\r\n", "" } });
        auto outcome = fetchAdList(options(), kEasyList, server.url(), folder, &first, 5000, stop, received, total);
        CHECK(outcome.result == AdListResult::Unchanged);
        CHECK(outcome.meta.checked == 5000);
        CHECK(lastRequest.find("If-None-Match: W/\"abc\"") != std::string::npos);
        CHECK(lastRequest.find("If-Modified-Since: Tue, 06 Oct 2026 05:14:11 GMT") != std::string::npos);
        CHECK(readAll(path) == good);
    }
    {
        Server server({ Answer { "HTTP/1.1 302 Found\r\nLocation: /moved.txt\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", "" }, ok(kList) });
        auto outcome = fetchAdList(options(), kEasyList, server.url(), folder, nullptr, 6000, stop, received, total);
        CHECK(outcome.result == AdListResult::Updated);
        CHECK(lastRequest.find("GET /moved.txt") == 0);
    }
    // The proxy picked at the time of the download carries the request.
    {
        Server server({ ok(kList) });
        auto through = options();
        bool asked = false;
        through.pickProxy = [&](std::string& proxy, bool& consoleProxy) {
            proxy = "http://127.0.0.1:" + std::to_string(server.port);
            consoleProxy = false;
            asked = true;
        };
        auto outcome = fetchAdList(through, kEasyList, "http://lists.example.invalid/easylist.txt", folder, nullptr, 6500, stop, received, total);
        CHECK(asked);
        CHECK(outcome.result == AdListResult::Updated);
        CHECK(lastRequest.find("GET http://lists.example.invalid/easylist.txt") == 0);
    }
    // Each failure from here on keeps the list that's there.
    struct Failing {
        const char* what;
        Answer answer;
        AdListResult result;
    };
    std::string big(kAdListDownloadMaxBytes + 10, 'x');
    std::string bigList = std::string(kList) + std::string(kAdListDownloadMaxBytes, '!');
    Answer chunkedBig { "HTTP/1.1 200 OK\r\nConnection: close\r\n\r\n", bigList };
    Failing failing[] = {
        { "timeout", { ok(kList).head, kList, -1, 2500 }, AdListResult::Unreachable },
        { "cut off", { ok(kList).head, kList, 40, 0 }, AdListResult::Unreachable },
        { "too big by Content-Length", ok(big), AdListResult::TooBig },
        { "too big with no length", chunkedBig, AdListResult::TooBig },
        { "wrong first line", ok("<!doctype html><html><body>Not here</body></html>\n"), AdListResult::NotAList },
        { "no rules", ok("[Adblock Plus 2.0]\n! Title: Empty\n"), AdListResult::NotAList },
        { "server error", { "HTTP/1.1 500 Internal Server Error\r\nContent-Length: 0\r\nConnection: close\r\n\r\n", "" }, AdListResult::Unreachable },
    };
    for (const auto& test : failing) {
        good = readAll(path);
        Server server({ test.answer });
        auto outcome = fetchAdList(options(), kEasyList, server.url(), folder, nullptr, 7000, stop, received, total);
        if (outcome.result != test.result)
            fprintf(stderr, "adlist-download-test: %s gave %d (%s)\n", test.what, static_cast<int>(outcome.result), outcome.detail.c_str());
        CHECK(outcome.result == test.result);
        CHECK(readAll(path) == good);
    }
    // Nothing listening.
    {
        int port;
        {
            Server server({ });
            port = server.port;
        }
        auto outcome = fetchAdList(options(), kEasyList, "http://127.0.0.1:" + std::to_string(port) + "/x", folder, nullptr, 0, stop, received, total);
        CHECK(outcome.result == AdListResult::Unreachable);
        CHECK(adListError(outcome.result, "https://easylist.to/easylist/easylist.txt") == ownText("Own_AdList_Unreachable", { "easylist.to" }));
    }
    // A stop, as Back does, before anything answers.
    {
        std::atomic<bool> stopNow { true };
        auto outcome = fetchAdList(options(), kEasyList, "http://127.0.0.1:9/x", folder, nullptr, 0, stopNow, received, total);
        CHECK(outcome.result == AdListResult::Canceled);
    }
}

static void updater(const std::string& dataDir)
{
    std::string privacy = "[Adblock Plus 2.0]\n! Title: EasyPrivacy\n||tracker.example^\n";
    Server server({ ok(kList), ok(privacy) });
    AdListUpdater updater(options(), dataDir);
    AdListPlan plan;
    plan.fetch.push_back({ kEasyList, server.url(), true });
    plan.fetch.push_back({ kEasyPrivacy, server.url("/easyprivacy.txt"), true });
    plan.join = { "easylist", "easyprivacy" };
    plan.now = 1791266400;
    CHECK(updater.start(plan));
    CHECK(!updater.start(plan));
    AdListReport report;
    for (int i = 0; i < 500 && !updater.take(report); ++i)
        usleep(10000);
    CHECK(report.joined);
    CHECK(report.error.empty());
    CHECK(report.meta.size() == 2);
    std::string joined = readAll(dataDir + "/adblock.txt");
    CHECK(joined.find("||ads.example^") != std::string::npos);
    CHECK(joined.find("||tracker.example^") != std::string::npos);
    auto meta = parseAdListMeta(readAll(dataDir + "/adblock/lists.txt"));
    CHECK(meta.size() == 2 && meta[1].title == "EasyPrivacy" && meta[1].rules == 1);

    // Trackers off: no fetch, adblock.txt again from EasyList alone.
    AdListPlan alone;
    alone.join = { "easylist" };
    alone.meta = meta;
    CHECK(updater.start(alone));
    for (int i = 0; i < 500 && !updater.take(report); ++i)
        usleep(10000);
    CHECK(report.joined);
    joined = readAll(dataDir + "/adblock.txt");
    CHECK(joined.find("||tracker.example^") == std::string::npos);
    CHECK(joined.find("||ads.example^") != std::string::npos);
}

static AdListReport runPlan(AdListUpdater& updater, const AdListPlan& plan)
{
    AdListReport report;
    CHECK(updater.start(plan));
    for (int i = 0; i < 1000 && !updater.take(report); ++i)
        usleep(10000);
    return report;
}

// A join that can't be saved, or comes out bigger than the filter reads, keeps the adblock.txt
// there and leaves the lists without an ETag, so the next update fetches and joins them again.
static void failedJoins(const std::string& dataDir)
{
    std::string working = readAll(dataDir + "/adblock.txt");
    AdListPlan plan;
    plan.fetch.push_back({ kEasyList, "", true });
    plan.join = { "easylist" };
    plan.now = 1791266400;
    plan.meta = parseAdListMeta(readAll(dataDir + "/adblock/lists.txt"));

    auto refusing = options();
    refusing.save = [](const std::string& path, const std::string& data) { return path.find("adblock.txt") == std::string::npos && save(path, data); };
    {
        Server server({ ok(kList, "ETag: \"v2\"\r\n") });
        plan.fetch[0].url = server.url();
        AdListUpdater updater(refusing, dataDir);
        auto report = runPlan(updater, plan);
        CHECK(!report.joined);
        CHECK(report.error == adListError(AdListResult::SaveFailed, { }));
        CHECK(findAdListMeta(report.meta, "easylist") && findAdListMeta(report.meta, "easylist")->etag.empty());
        auto saved = parseAdListMeta(readAll(dataDir + "/adblock/lists.txt"));
        CHECK(findAdListMeta(saved, "easylist") && findAdListMeta(saved, "easylist")->etag.empty());
        CHECK(readAll(dataDir + "/adblock.txt") == working);
        plan.meta = report.meta;
    }
    {
        Server server({ ok(kList, "ETag: \"v2\"\r\n") });
        plan.fetch[0].url = server.url();
        AdListUpdater updater(options(), dataDir);
        auto report = runPlan(updater, plan);
        CHECK(lastRequest.find("If-None-Match") == std::string::npos);
        CHECK(report.joined && report.error.empty());
        CHECK(findAdListMeta(report.meta, "easylist") && findAdListMeta(report.meta, "easylist")->etag == "\"v2\"");
        working = readAll(dataDir + "/adblock.txt");
        plan.meta = report.meta;
    }
    {
        std::string huge = "[Adblock Plus 2.0]\n! Title: EasyList\n";
        while (huge.size() <= kAdBlockListMaxBytes)
            huge += "||a" + std::to_string(huge.size()) + ".example^\n";
        Server server({ ok(huge, "ETag: \"v3\"\r\n") });
        plan.fetch[0].url = server.url();
        AdListUpdater updater(options(), dataDir);
        auto report = runPlan(updater, plan);
        CHECK(!report.joined);
        CHECK(report.error == adListError(AdListResult::TooBig, { }));
        CHECK(findAdListMeta(report.meta, "easylist") && findAdListMeta(report.meta, "easylist")->etag.empty());
        CHECK(readAll(dataDir + "/adblock.txt") == working);
        plan.meta = report.meta;
    }
    // Block Ads turned off once a new list is saved and before adblock.txt is put together.
    std::string newer = "[Adblock Plus 2.0]\n! Title: EasyList\n||newer.example^\n";
    {
        Server server({ ok(newer, "ETag: \"v4\"\r\n") });
        plan.fetch[0].url = server.url();
        plan.meta[0].checked = 1000;
        AdListUpdater* running = nullptr;
        auto canceling = options();
        canceling.save = [&running](const std::string& path, const std::string& data) {
            if (path.find("easylist.txt") != std::string::npos)
                running->cancel();
            return save(path, data);
        };
        AdListUpdater updater(canceling, dataDir);
        running = &updater;
        auto report = runPlan(updater, plan);
        CHECK(!report.joined);
        CHECK(readAll(dataDir + "/adblock.txt") == working);
        auto saved = parseAdListMeta(readAll(dataDir + "/adblock/lists.txt"));
        CHECK(findAdListMeta(saved, "easylist") && findAdListMeta(saved, "easylist")->etag.empty());
        CHECK(findAdListMeta(saved, "easylist") && adListStale(*findAdListMeta(saved, "easylist"), plan.now));
        plan.meta = report.meta;
    }
    // The next update fetches it whole and joins it. lists.txt not saving is said, and adblock.txt
    // still counts.
    {
        Server server({ ok(newer, "ETag: \"v4\"\r\n") });
        plan.fetch[0].url = server.url();
        auto refusingMeta = options();
        refusingMeta.save = [](const std::string& path, const std::string& data) { return path.find("lists.txt") == std::string::npos && save(path, data); };
        AdListUpdater updater(refusingMeta, dataDir);
        auto report = runPlan(updater, plan);
        CHECK(lastRequest.find("If-None-Match") == std::string::npos);
        CHECK(report.joined);
        CHECK(report.error == adListError(AdListResult::SaveFailed, { }));
        CHECK(readAll(dataDir + "/adblock.txt").find("||newer.example^") != std::string::npos);
    }
}

static void status()
{
    AdListStatus status;
    CHECK(adListStatusLine(status) == ownText("Own_AdList_None"));
    status.downloading = true;
    status.downloadingTitle = "EasyList";
    status.received = 1200000;
    status.total = 2400000;
    CHECK(adListStatusLine(status) == ownText("Own_AdList_DownloadTotal", { "EasyList", "1.2", "2.4" }));
    status.total = 0;
    CHECK(adListStatusLine(status) == ownText("Own_AdList_Download", { "EasyList", "1.2" }));
    status = { };
    status.error = adListError(AdListResult::NotAList, "");
    CHECK(adListStatusLine(status) == ownText("Own_AdList_InvalidDownload"));
    CHECK(adListError(AdListResult::TooBig, "") == ownText("Own_AdList_TooBig"));
    status = { };
    AdListMeta easy;
    easy.name = "easylist";
    easy.title = "EasyList";
    easy.rules = 54977;
    easy.checked = 1791266400; // 2026-10-06
    status.lists.push_back(easy);
    CHECK(adListStatusLine(status) == ownText("Own_AdList_ListUpdated", { "EasyList", ownText("Own_Date_MonthDay", { ownText("Own_Date_Oct"), "6" }), "54,977" }));
    AdListMeta privacy = easy;
    privacy.name = "easyprivacy";
    privacy.title = "EasyPrivacy";
    privacy.rules = 1023;
    status.lists.push_back(privacy);
    CHECK(adListStatusLine(status) == ownText("Own_AdList_ListsUpdated", { ownText("Own_AdList_JoinNames", { "EasyList", "EasyPrivacy" }), ownText("Own_Date_MonthDay", { ownText("Own_Date_Oct"), "6" }), "56,000" }));
    status = { };
    status.ownList = true;
    CHECK(adListStatusLine(status) == ownText("Own_AdList_OwnList"));
}

static void rules()
{
    CHECK(startsLikeAdList("[Adblock Plus 2.0]\n"));
    CHECK(startsLikeAdList("\xEF\xBB\xBF! Title: Mine\n"));
    CHECK(!startsLikeAdList("||ads.example^\n"));
    CHECK(!startsLikeAdList("<html>"));
    CHECK(cosmeticRule("##.ad"));
    CHECK(cosmeticRule("example.com#@#.ad"));
    CHECK(cosmeticRule("example.com#?#div"));
    CHECK(cosmeticRule("example.com#$#abort-on-property-read x"));
    CHECK(!cosmeticRule("||ads.example^"));
    CHECK(!cosmeticRule("/ad#top"));
    CHECK(!cosmeticRule("||example.com/#/ad^"));
    CHECK(adListExpiresSeconds("4 days (update frequency)") == 4 * 24 * 3600);
    CHECK(adListExpiresSeconds("12 hours") == 12 * 3600);
    CHECK(adListExpiresSeconds("soon") == 0);
    AdListHeader header;
    unsigned dropped = 0;
    networkRulesOnly("[Adblock Plus 2.0]\n! Title: X\n||a.example^\n", header, dropped);
    CHECK(header.expires == kAdListDefaultExpires);

    std::vector<AdListMeta> lists;
    AdListMeta meta;
    meta.name = "easylist";
    meta.etag = "W/\"a\tb\"";
    meta.checked = 100;
    meta.expires = 50;
    putAdListMeta(lists, meta);
    auto back = parseAdListMeta(adListMetaText(lists));
    CHECK(back.size() == 1 && back[0].etag == "W/\"a b\"" && back[0].checked == 100);
    CHECK(!adListStale(back[0], 149));
    CHECK(adListStale(back[0], 150));
    CHECK(adListStale(back[0], 99));

    // Turning Block Ads on.
    CHECK(adBlockStart(false, nullptr, 0, false) == AdBlockStart::Download);
    CHECK(adBlockStart(false, &meta, 0, false) == AdBlockStart::Download);
    CHECK(adBlockStart(true, nullptr, 0, false) == AdBlockStart::EnableOwn);
    CHECK(adBlockStart(true, &meta, 120, false) == AdBlockStart::Enable);
    CHECK(adBlockStart(true, &meta, 200, false) == AdBlockStart::EnableAndRefresh);
    CHECK(adBlockStart(true, &meta, 200, true) == AdBlockStart::Enable);

    // What a start checks in the background: a stale list, and with Block Ads on a list that never
    // finished coming down, but not a user's own file that can't be read.
    CHECK(!adBlockStartCheck(false, false, true, nullptr, 0));
    CHECK(adBlockStartCheck(true, false, true, nullptr, 0));
    CHECK(adBlockStartCheck(true, false, false, &meta, 0));
    CHECK(!adBlockStartCheck(true, false, false, nullptr, 0));
    CHECK(adBlockStartCheck(true, true, false, &meta, 200));
    CHECK(!adBlockStartCheck(true, true, false, &meta, 120));
    CHECK(!adBlockStartCheck(true, true, false, nullptr, 200));

    // When each of the group's rows can be used.
    CHECK(adBlockRowUsable(AdBlockRow::BlockAds, false, false, false));
    CHECK(!adBlockRowUsable(AdBlockRow::BlockAds, true, false, true));
    CHECK(!adBlockRowUsable(AdBlockRow::UpdateList, false, false, false));
    CHECK(adBlockRowUsable(AdBlockRow::UpdateList, true, false, false));
    CHECK(!adBlockRowUsable(AdBlockRow::UpdateList, true, true, false));
    CHECK(!adBlockRowUsable(AdBlockRow::BlockTrackers, false, false, false));
    CHECK(adBlockRowUsable(AdBlockRow::BlockTrackers, true, false, false));
    CHECK(!adBlockRowUsable(AdBlockRow::BlockTrackers, true, true, false));
}

int main(int argc, char** argv)
{
    // The server writes on after curl hangs up on a body it refused.
    signal(SIGPIPE, SIG_IGN);
    std::string dir = argc > 1 ? argv[1] : "build/adlist-download";
    mkdir(dir.c_str(), 0777);
    mkdir((dir + "/adblock").c_str(), 0777);
    rules();
    status();
    downloads(dir + "/adblock");
    updater(dir);
    failedJoins(dir);
    if (failures) {
        fprintf(stderr, "adlist-download-test: %d failed\n", failures);
        return 1;
    }
    printf("adlist-download-test: passed\n");
    return 0;
}
