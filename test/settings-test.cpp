// Mac checks for Settings.cpp: settings.txt read back as written less the proxy's password, an old
// file's password read once, and hand edits with CRLF line ends, a byte order mark, no last line
// end or unknown names.

#include "StockMessages.h"
#include "../src/OwnText.h"

#include "../src/Settings.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>
#include <vector>
#include <wiiucompat.h>

using namespace BiscottiWeb;

static int failures = 0;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

// The SD card writer, run in place.
extern "C" void wiiu_writer_call(void (*work)(void*), void* context)
{
    work(context);
}

extern "C" void wiiu_writer_save(const char* path, const void* data, size_t length)
{
    FILE* file = fopen(path, "wb");
    if (!file)
        return;
    fwrite(data, 1, length, file);
    fclose(file);
}

// Saves that fail on purpose, for the save failure check.
static int failingSaves;

extern "C" int wiiu_save_file(const char* path, const void* data, size_t length)
{
    if (failingSaves > 0) {
        --failingSaves;
        return -1;
    }
    wiiu_writer_save(path, data, length);
    return 0;
}

extern "C" int wiiu_recover_file(const char*)
{
    return 0;
}

static std::string folder;

static void write(const std::string& contents)
{
    wiiu_writer_save((folder + "/settings.txt").c_str(), contents.data(), contents.size());
}

static void roundTrip()
{
    SettingsStore store(folder);
    auto& values = store.values();
    values.engine = SearchEngine::Yahoo;
    values.proxy = { true, "proxy.example", "8080", true, "a\tuser", "pass\\word\n" };
    values.dragInvert = true;
    values.imageShareUrl = "https://share.example/path?a=1";
    values.saveLogins = false;
    values.blockAds = true;
    values.blockTrackers = true;
    CHECK(store.save());
    SettingsStore read(folder);
    CHECK(read.load());
    // The proxy's password isn't written to settings.txt; logins.bin keeps it.
    Settings expected = values;
    expected.proxy.password.clear();
    CHECK(read.values() == expected);
    values.saveLogins = true;
    CHECK(store.save());
    CHECK(read.load());
    CHECK(read.values().saveLogins);
    CHECK(read.values().blockAds);
    CHECK(read.values().blockTrackers);
    values.blockAds = false;
    CHECK(store.save());
    CHECK(read.load());
    CHECK(!read.values().blockAds);
}

// A settings.txt from before logins.bin has the proxy's password, which is read for moving over.
// A save the card refuses twice is reported once; one that works on the second try isn't.
static void saveFailure()
{
    SettingsStore store(folder);
    CHECK(!store.takeSaveFailure());
    failingSaves = 1;
    store.save();
    CHECK(!store.takeSaveFailure());
    failingSaves = 2;
    store.save();
    CHECK(store.takeSaveFailure());
    CHECK(!store.takeSaveFailure());
    failingSaves = 0;
}

static void oldProxyPassword()
{
    write("Biscotti Web settings 1\nproxy\t1\nproxy.authentication\t1\nproxy.user\tme\nproxy.password\tp\\tw\n");
    SettingsStore store(folder);
    CHECK(store.load());
    CHECK(store.values().proxy.password == "p\tw");
    CHECK(store.values().saveLogins);
    auto text = [] {
        std::string text;
        FILE* file = fopen((folder + "/settings.txt").c_str(), "rb");
        char buffer[1024];
        size_t read;
        while (file && (read = fread(buffer, 1, sizeof(buffer), file)) > 0)
            text.append(buffer, read);
        if (file)
            fclose(file);
        return text;
    };
    // It stays until a save that waited on logins.bin, and a new one is never written.
    store.values().proxy.password = "new";
    CHECK(store.save());
    CHECK(text().find("proxy.password\tp\\tw\n") != std::string::npos);
    CHECK(text().find("new") == std::string::npos);
    CHECK(text().find("logins.save\t1") != std::string::npos);
    // One that waited on a logins.bin save that failed writes nothing.
    std::string before = text();
    store.values().dragInvert = true;
    CHECK(store.save(std::make_shared<std::atomic<bool>>(false)));
    CHECK(text() == before);
    CHECK(store.takeSaveFailure());
    CHECK(store.save(std::make_shared<std::atomic<bool>>(true)));
    CHECK(text().find("proxy.password") == std::string::npos);
    CHECK(text().find("drag.invert\t1") != std::string::npos);
    CHECK(store.save());
    CHECK(text().find("proxy.password") == std::string::npos);
    // A new load reads it again.
    write("Biscotti Web settings 1\nproxy.password\tp\n");
    CHECK(store.load());
    CHECK(store.save());
    CHECK(text().find("proxy.password\tp\n") != std::string::npos);
    // Reset Save Data drops it.
    store.reset();
    CHECK(store.save());
    CHECK(text().find("proxy.password") == std::string::npos);
}

static void handEdits()
{
    const std::string lines[] = { "Biscotti Web settings 1", "engine\tgoogle", "proxy\t1", "proxy.server\thost", "proxy.port\t3128" };
    for (const char* end : { "\n", "\r\n" }) {
        for (bool mark : { false, true }) {
            std::string text = mark ? "\xEF\xBB\xBF" : "";
            for (auto& line : lines)
                text += line + end;
            write(text);
            SettingsStore store(folder);
            CHECK(store.load());
            CHECK(store.values().engine == SearchEngine::Google);
            CHECK(store.values().proxy.use);
            CHECK(store.values().proxy.server == "host");
            CHECK(store.values().proxy.port == "3128");
        }
    }
    // No line end after the last line, and a name it doesn't know.
    write("Biscotti Web settings 1\r\nsomething\tnew\r\nproxy.port\t80");
    SettingsStore store(folder);
    CHECK(store.load());
    CHECK(store.values().proxy.port == "80");
    CHECK(!store.values().dragInvert);
    // A file from before the drag's line has none, which leaves it as it was.
    write("Biscotti Web settings 1\nengine\tyahoo\n");
    CHECK(store.load());
    CHECK(!store.values().dragInvert);
    write("Biscotti Web settings 1\ndrag.invert\t1\n");
    CHECK(store.load());
    CHECK(store.values().dragInvert);
    // Block Ads is off without its line and with anything but 1.
    CHECK(!store.values().blockAds);
    write("Biscotti Web settings 1\nadblock\t1\n");
    CHECK(store.load());
    CHECK(store.values().blockAds);
    write("Biscotti Web settings 1\nadblock\tyes\n");
    CHECK(store.load());
    CHECK(!store.values().blockAds);
    // The Image Share address is read with its edges trimmed, and a file without the line has none.
    write("Biscotti Web settings 1\nimageshare.url\t  https://share.example/  \n");
    CHECK(store.load());
    CHECK(store.values().imageShareUrl == "https://share.example/");
    write("Biscotti Web settings 1\nimageshare.url\t \n");
    CHECK(store.load());
    CHECK(store.values().imageShareUrl.empty());
    write("Biscotti Web settings 1\nengine\tyahoo\n");
    CHECK(store.load());
    CHECK(store.values().imageShareUrl.empty());
    // Another format, or none, is the defaults.
    write("Biscotti Web settings 2\nengine\tgoogle\n");
    CHECK(!store.load());
    CHECK(store.values() == Settings {});
    write("");
    store.load();
    CHECK(store.values() == Settings {});
}

static void stockAgent()
{
    CHECK(stockUserAgent("US") == "Mozilla/5.0 (Nintendo WiiU) AppleWebKit/536.30 (KHTML, like Gecko) NX/3.0.4.2.13 NintendoBrowser/4.3.2.11274.US");
    CHECK(stockUserAgent("EU").size() == stockUserAgent("US").size());
    CHECK(stockUserAgent("JP").find("NintendoBrowser/4.3.2.11274.JP") != std::string::npos);
    CHECK(stockUserAgent("US").find('<') == std::string::npos);
    CHECK(userAgent(kDefaultUserAgent, "en", "US", "US").empty());
    CHECK(userAgent(kWiiUUserAgent, "", "", "US") == stockUserAgent("US"));
    CHECK(userAgent(kWiiUUserAgent, "en", "US", "EU") == stockUserAgent("EU"));
    // The default sends the engine's agent, never an empty one.
    CHECK(agentToSend(kDefaultUserAgent, "en", "US", "US", "engine agent") == "engine agent");
    CHECK(agentToSend(kWiiUUserAgent, "en", "US", "US", "engine agent") == stockUserAgent("US"));
    CHECK(agentToSend(2, "en", "US", "US", "engine agent") == userAgent(2, "en", "US", "US"));
    for (int choice = 0; choice < kUserAgentCount; ++choice)
        CHECK(!agentToSend(choice, "en", "US", "US", "engine agent").empty());
}

// The list opens on "Default (WebKit)", which overrides nothing, then the console's own choices in the
// order they had, Wii U first of them.
static void agentList()
{
    CHECK(kUserAgentCount == 13);
    CHECK(kDefaultUserAgent == 0 && kWiiUUserAgent == 1);
    const std::string names[] = { ownText("Own_UserAgent_Default"), stockText("Config_UserAgent_DefaultText"), ownText("Own_UserAgent_Wii"), ownText("Own_UserAgent_3DS"), ownText("Own_UserAgent_Android"), ownText("Own_UserAgent_AndroidTablet"), ownText("Own_UserAgent_Chrome"), ownText("Own_UserAgent_Firefox"),
        ownText("Own_UserAgent_IE"), ownText("Own_UserAgent_IETouch"), ownText("Own_UserAgent_IPad"), ownText("Own_UserAgent_IPhone"), ownText("Own_UserAgent_Safari") };
    for (int choice = 0; choice < kUserAgentCount; ++choice)
        CHECK(std::string(userAgentName(choice)) == names[choice]);
    CHECK(std::string(userAgentName(-1)).empty() && std::string(userAgentName(kUserAgentCount)).empty());
    // Only the default sends nothing; an out-of-range choice sends nothing too.
    CHECK(userAgent(0, "en", "US", "US").empty());
    CHECK(userAgent(-1, "en", "US", "US").empty() && userAgent(kUserAgentCount, "en", "US", "US").empty());
    for (int choice = 1; choice < kUserAgentCount; ++choice) {
        std::string agent = userAgent(choice, "en", "US", "US");
        CHECK(!agent.empty() && agent.find('<') == std::string::npos);
    }
    // The other choices keep their agents and fills.
    CHECK(userAgent(2, "en", "US", "US") == "Opera/9.30 (Nintendo Wii; U; ; 3642; en)");
    CHECK(userAgent(3, "en", "US", "EU") == "Mozilla/5.0 (Nintendo 3DS; U; ; en) Version/1.7552.EU");
    CHECK(userAgent(4, "de", "US", "EU").find("Android 4.2.2; de-us;") != std::string::npos);
    CHECK(userAgent(12, "en", "US", "US").find("Version/6.0.4 Safari/536.29.13") != std::string::npos);
    // Nothing is stored for the choice, so a settings file from before has nothing to carry over: the
    // choice stays the session's, and a file naming one is read as it always was.
    write("Biscotti Web settings 1\nuseragent\t0\nengine\tgoogle\n");
    SettingsStore store(folder);
    CHECK(store.load());
    CHECK(store.values().engine == SearchEngine::Google);
    CHECK(store.values() == [] { Settings expected; expected.engine = SearchEngine::Google; return expected; }());
}

static void languages()
{
    CHECK((acceptLanguages("en", "US") == std::vector<std::string> { "en-US", "en" }));
    CHECK((acceptLanguages("ja", "JP") == std::vector<std::string> { "ja-JP", "ja" }));
    CHECK((acceptLanguages("fr", "EU") == std::vector<std::string> { "fr" }));
    CHECK((acceptLanguages("en", "") == std::vector<std::string> { "en" }));
}

int main()
{
    if (!loadStockMessages())
        return 0;
    char made[] = "/tmp/settings-test.XXXXXX";
    if (!mkdtemp(made))
        return 1;
    folder = made;
    roundTrip();
    saveFailure();
    oldProxyPassword();
    handEdits();
    stockAgent();
    agentList();
    languages();
    unlink((folder + "/settings.txt").c_str());
    rmdir(made);
    if (failures)
        fprintf(stderr, "%d checks failed\n", failures);
    else
        printf("settings-test: all checks pass\n");
    return failures ? 1 : 0;
}
