// Mac checks for ProxyPassword.h with Settings.cpp and LoginStore.cpp: moving an older settings.txt's
// proxy password into logins.bin, and saving the proxy page, on a writer that runs its jobs only when
// drained, with logins.bin or settings.txt refusing saves and starts cut off between jobs. After each,
// the password is on the card in one file or the other, and the next start finishes the move.

#include "../src/ProxyPassword.h"

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <utility>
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

// The SD card writer's jobs, in order, run by drain().
static std::vector<std::pair<void (*)(void*), void*>> queued;

extern "C" void wiiu_writer_call(void (*work)(void*), void* context)
{
    queued.emplace_back(work, context);
}

// Runs the first count jobs, all of them by default, in order.
static void drain(size_t count = SIZE_MAX)
{
    size_t at = 0;
    while (at < queued.size() && at < count) {
        auto [work, context] = queued[at++];
        work(context);
    }
    queued.erase(queued.begin(), queued.begin() + at);
}

// A start cut off: the jobs still queued never run. Each one frees what it holds when it runs, so
// they run with saves refused.
static bool refuseAll = false;

static void cutOff()
{
    refuseAll = true;
    drain();
    refuseAll = false;
}

// Saves to a path ending in this name fail.
static std::string refuse;

// With cutAfter at 0 or more, the power goes after that many of the saves' steps: the save stops
// where it is and nothing after it reaches the card.
static int cutAfter = -1;
static int stepsTaken = 0;
static bool powerGone = false;

static bool go()
{
    if (powerGone || (cutAfter >= 0 && stepsTaken++ >= cutAfter))
        powerGone = true;
    return !powerGone;
}

static bool exists(const std::string& path)
{
    struct stat info;
    return !stat(path.c_str(), &info);
}

// The steps sdwrite.c's replaceFile takes: a lone .new becomes the file, a first save leaves an empty
// file under the name, then the data goes to .new, the old file goes and .new takes its name.
extern "C" int wiiu_save_file(const char* path, const void* data, size_t length)
{
    std::string name = path;
    if (refuseAll || (!refuse.empty() && name.size() >= refuse.size() && !name.compare(name.size() - refuse.size(), refuse.size(), refuse)))
        return -1;
    std::string partial = name + ".new";
    if (!exists(name) && exists(partial)) {
        if (!go() || rename(partial.c_str(), path))
            return -1;
    }
    if (!exists(name)) {
        if (!go())
            return -1;
        FILE* empty = fopen(path, "wb");
        if (!empty)
            return -1;
        fclose(empty);
    }
    if (!go())
        return -1;
    FILE* file = fopen(partial.c_str(), "wb");
    if (!file)
        return -1;
    if (!go()) {
        fclose(file);
        return -1;
    }
    bool ok = fwrite(data, 1, length, file) == length;
    ok = fclose(file) == 0 && ok;
    if (ok) {
        if (!go())
            return -1;
        ok = !unlink(path) || errno == ENOENT;
    }
    if (ok) {
        if (!go())
            return -1;
        return rename(partial.c_str(), path) ? -1 : 0;
    }
    unlink(partial.c_str());
    return -1;
}

// sdwrite.c's: with both there the old file is whole, with .new alone it's the new one.
extern "C" int wiiu_recover_file(const char* path)
{
    std::string partial = std::string(path) + ".new";
    if (!exists(partial))
        return 0;
    if (exists(path))
        return unlink(partial.c_str()) ? -1 : 1;
    return rename(partial.c_str(), path) ? -1 : 2;
}

static std::string folder;
const char* const kKey = "console one";
const char* const kOld = "made-up-old-proxy-pw";
const char* const kOldSettings = "Biscotti Web settings 1\nproxy\t1\nproxy.server\tproxy.example\nproxy.port\t8080\nproxy.authentication\t1\n"
                                 "proxy.user\tme\nproxy.password\tmade-up-old-proxy-pw\n";

static std::string bytesOf(const std::string& name)
{
    std::string bytes;
    if (FILE* file = fopen((folder + "/" + name).c_str(), "rb")) {
        char buffer[4096];
        size_t read;
        while ((read = fread(buffer, 1, sizeof(buffer), file)) > 0)
            bytes.append(buffer, read);
        fclose(file);
    }
    return bytes;
}

static void put(const std::string& name, const std::string& bytes)
{
    FILE* file = fopen((folder + "/" + name).c_str(), "wb");
    fwrite(bytes.data(), 1, bytes.size(), file);
    fclose(file);
}

static void clear()
{
    if (DIR* directory = opendir(folder.c_str())) {
        std::vector<std::string> names;
        while (dirent* entry = readdir(directory)) {
            if (entry->d_name[0] != '.')
                names.push_back(entry->d_name);
        }
        closedir(directory);
        for (auto& name : names)
            unlink((folder + "/" + name).c_str());
    }
}

// What openLogins in Browser.cpp does at a start.
static ProxyStart start(SettingsStore& settings, LoginStore& logins)
{
    settings.load();
    logins.load();
    return startProxyPassword(settings, logins);
}

// The proxy password as the next start sees it, after it moves, with every file saved.
static std::string afterRestart()
{
    SettingsStore settings(folder);
    LoginStore logins(folder, kKey);
    start(settings, logins);
    drain();
    return settings.values().proxy.password;
}

static bool settingsHasOld()
{
    return bytesOf("settings.txt").find(std::string("proxy.password\t") + kOld) != std::string::npos;
}

// The password sealed in logins.bin, or empty.
static std::string sealedPassword()
{
    LoginStore logins(folder, kKey);
    return logins.load() == LoginStore::Loaded::Opened ? logins.records().proxyPassword : std::string();
}

// A logins.bin with one saved login and no proxy password.
static std::string vaultWithLogin()
{
    LoginStore logins(folder, kKey);
    logins.load();
    remember(logins.records(), "https://a.example", "sample-user", "made-up-pw");
    logins.save();
    drain();
    return bytesOf("logins.bin");
}

static void moved()
{
    clear();
    put("settings.txt", kOldSettings);
    SettingsStore settings(folder);
    LoginStore logins(folder, kKey);
    start(settings, logins);
    drain();
    CHECK(sealedPassword() == kOld);
    CHECK(!settingsHasOld());
    CHECK(bytesOf("settings.txt").find("proxy.server\tproxy.example") != std::string::npos);
    CHECK(afterRestart() == kOld);
}

// logins.bin refused: settings.txt isn't written and keeps the password, and the next start moves it.
static void sealRefused()
{
    clear();
    const std::string vault = vaultWithLogin();
    put("settings.txt", kOldSettings);
    {
        SettingsStore settings(folder);
        LoginStore logins(folder, kKey);
        refuse = "logins.bin";
        start(settings, logins);
        drain();
        refuse.clear();
        CHECK(logins.takeSaveFailure());
        CHECK(settings.takeSaveFailure());
        CHECK(bytesOf("logins.bin") == vault);
        CHECK(bytesOf("settings.txt") == kOldSettings);
        // A later save of something else keeps it too.
        settings.values().dragInvert = true;
        settings.save();
        drain();
        CHECK(settingsHasOld());
        CHECK(bytesOf("settings.txt").find("drag.invert\t1") != std::string::npos);
    }
    CHECK(afterRestart() == kOld);
    CHECK(sealedPassword() == kOld);
    CHECK(!settingsHasOld());
    LoginStore logins(folder, kKey);
    CHECK(logins.load() == LoginStore::Loaded::Opened && loginFor(logins.records(), "https://a.example"));
}

// settings.txt refused after logins.bin took it: both have it, and the next start drops it from
// settings.txt.
static void settingsRefused()
{
    clear();
    put("settings.txt", kOldSettings);
    {
        SettingsStore settings(folder);
        LoginStore logins(folder, kKey);
        refuse = "settings.txt";
        start(settings, logins);
        drain();
        refuse.clear();
        CHECK(settings.takeSaveFailure());
        CHECK(sealedPassword() == kOld);
        CHECK(bytesOf("settings.txt") == kOldSettings);
    }
    CHECK(afterRestart() == kOld);
    CHECK(!settingsHasOld());
}

// Cut off before any job and between the two: nothing is lost either way.
static void cutShort()
{
    for (size_t ran : { 0, 1 }) {
        clear();
        put("settings.txt", kOldSettings);
        {
            SettingsStore settings(folder);
            LoginStore logins(folder, kKey);
            start(settings, logins);
            drain(ran);
            cutOff();
        }
        CHECK(bytesOf("settings.txt") == kOldSettings);
        CHECK(sealedPassword() == (ran ? kOld : ""));
        CHECK(afterRestart() == kOld);
        CHECK(sealedPassword() == kOld);
        CHECK(!settingsHasOld());
    }
}

// An unopened logins.bin that can't be set aside: neither file changes.
static void setAsideRefused()
{
    clear();
    const std::string vault = vaultWithLogin();
    put("settings.txt", kOldSettings);
    {
        SettingsStore settings(folder);
        LoginStore logins(folder, "console two");
        settings.load();
        CHECK(logins.load() == LoginStore::Loaded::Unopened);
        CHECK(saveProxyPassword(settings, logins));
        chmod(folder.c_str(), 0555);
        drain();
        chmod(folder.c_str(), 0755);
        CHECK(logins.takeSaveFailure());
        CHECK(bytesOf("logins.bin") == vault);
        CHECK(bytesOf("settings.txt") == kOldSettings);
    }
    CHECK(afterRestart() == kOld);
}

// One too long for logins.bin leaves logins.bin as it was, every login still opening, and stays in
// settings.txt.
static void tooLong()
{
    clear();
    const std::string vault = vaultWithLogin();
    std::string longOne(kMaxLoginField + 1, 'x');
    put("settings.txt", std::string(kOldSettings) + "proxy.password\t" + longOne + "\n");
    {
        SettingsStore settings(folder);
        LoginStore logins(folder, kKey);
        start(settings, logins);
        drain();
        CHECK(settings.values().proxy.password == longOne);
        CHECK(bytesOf("logins.bin") == vault);
        CHECK(bytesOf("settings.txt").find("proxy.password\t" + longOne) != std::string::npos);
        // And the store won't seal one put there.
        logins.records().proxyPassword = longOne;
        CHECK(!logins.save());
        CHECK(queued.empty());
    }
    LoginStore logins(folder, kKey);
    CHECK(logins.load() == LoginStore::Loaded::Opened && loginFor(logins.records(), "https://a.example"));
}

// The proxy page saved with logins.bin refused: settings.txt keeps the old server, so the two still
// match.
static void pageRefused()
{
    clear();
    {
        SettingsStore settings(folder);
        LoginStore logins(folder, kKey);
        start(settings, logins);
        settings.values().proxy = { true, "old.example", "8080", true, "me", "made-up-first" };
        CHECK(saveProxyPassword(settings, logins));
        drain();
        const std::string before = bytesOf("settings.txt");
        settings.values().proxy = { true, "new.example", "8080", true, "you", "made-up-second" };
        refuse = "logins.bin";
        CHECK(saveProxyPassword(settings, logins));
        drain();
        refuse.clear();
        CHECK(bytesOf("settings.txt") == before);
        CHECK(sealedPassword() == "made-up-first");
        CHECK(bytesOf("settings.txt").find("made-up") == std::string::npos);
        // A later save of something else keeps the proxy settings settings.txt has, so the pair holds.
        settings.values().dragInvert = true;
        settings.save();
        drain();
        CHECK(bytesOf("settings.txt").find("proxy.server\told.example") != std::string::npos);
        CHECK(bytesOf("settings.txt").find("proxy.user\tme") != std::string::npos);
        CHECK(bytesOf("settings.txt").find("drag.invert\t1") != std::string::npos);
        // One the card refuses too leaves them held.
        refuse = "settings.txt";
        settings.save();
        drain();
        refuse.clear();
        CHECK(settings.takeSaveFailure());
        settings.save();
        drain();
        CHECK(bytesOf("settings.txt").find("proxy.server\told.example") != std::string::npos);
        // Once logins.bin takes the page's save, settings.txt gets the new ones.
        CHECK(saveProxyPassword(settings, logins));
        drain();
        CHECK(bytesOf("settings.txt").find("proxy.server\tnew.example") != std::string::npos);
        CHECK(bytesOf("settings.txt").find("proxy.user\tyou") != std::string::npos);
        CHECK(sealedPassword() == "made-up-second");
    }
    {
        // Reset Save Data's defaults aren't held back.
        SettingsStore settings(folder);
        LoginStore logins(folder, kKey);
        start(settings, logins);
        settings.values().proxy = { true, "third.example", "8080", true, "them", "made-up-third" };
        refuse = "logins.bin";
        saveProxyPassword(settings, logins);
        drain();
        refuse.clear();
        settings.reset();
        settings.save();
        drain();
        CHECK(bytesOf("settings.txt").find("proxy.server\t\n") != std::string::npos);
    }
    // No key: settings.txt is saved alone, without the password.
    {
        SettingsStore settings(folder);
        LoginStore none(folder, "");
        settings.load();
        none.load();
        settings.values().proxy.password = "made-up-third";
        CHECK(!saveProxyPassword(settings, none));
        drain();
        CHECK(bytesOf("settings.txt").find("made-up") == std::string::npos);
    }
}

// Every settings.txt save of two runs refused after logins.bin took the password, which changed in
// between: the next start keeps logins.bin's newer one.
static void newerKept()
{
    clear();
    put("settings.txt", kOldSettings);
    {
        SettingsStore settings(folder);
        LoginStore logins(folder, kKey);
        refuse = "settings.txt";
        CHECK(start(settings, logins) == ProxyStart::Moved);
        drain();
        settings.values().proxy.password = "made-up-newer";
        CHECK(saveProxyPassword(settings, logins));
        drain();
        refuse.clear();
        CHECK(sealedPassword() == "made-up-newer");
        CHECK(settingsHasOld());
    }
    {
        SettingsStore settings(folder);
        LoginStore logins(folder, kKey);
        CHECK(start(settings, logins) == ProxyStart::Dropped);
        drain();
        CHECK(settings.values().proxy.password == "made-up-newer");
    }
    CHECK(sealedPassword() == "made-up-newer");
    CHECK(!settingsHasOld());
    CHECK(afterRestart() == "made-up-newer");
}

// The shared settings.txt a user took over loses its password once that user's logins.bin has one.
static void sharedDropped()
{
    clear();
    put("settings.txt", kOldSettings);
    SettingsStore shared(folder);
    CHECK(!dropSharedPassword(shared, false));
    CHECK(queued.empty());
    CHECK(dropSharedPassword(shared, true));
    drain();
    CHECK(!settingsHasOld());
    CHECK(bytesOf("settings.txt").find("proxy.server\tproxy.example") != std::string::npos);
    CHECK(!dropSharedPassword(shared, true));
    CHECK(queued.empty());
}

// The power going at each step of the move's two saves: the next start still ends with the password
// in logins.bin alone.
static void powerCuts()
{
    for (int steps = 0; steps <= 12; ++steps) {
        clear();
        put("settings.txt", kOldSettings);
        {
            SettingsStore settings(folder);
            LoginStore logins(folder, kKey);
            cutAfter = steps;
            stepsTaken = 0;
            start(settings, logins);
            drain();
            cutAfter = -1;
            powerGone = false;
        }
        CHECK(afterRestart() == kOld);
        CHECK(sealedPassword() == kOld);
        CHECK(!settingsHasOld());
        CHECK(bytesOf("settings.txt").find("proxy.server\tproxy.example") != std::string::npos);
        // and an empty logins.bin a cut first save left isn't set aside as one from another console.
        bool setAside = false;
        if (DIR* directory = opendir(folder.c_str())) {
            while (dirent* entry = readdir(directory))
                setAside = setAside || !strncmp(entry->d_name, "logins-unopened-", 16);
            closedir(directory);
        }
        CHECK(!setAside);
    }
}

int main()
{
    char tmpl[] = "/tmp/proxy-password-test-XXXXXX";
    const char* made = mkdtemp(tmpl);
    if (!made) {
        perror("mkdtemp");
        return 1;
    }
    folder = made;
    moved();
    sealRefused();
    settingsRefused();
    cutShort();
    setAsideRefused();
    tooLong();
    pageRefused();
    newerKept();
    sharedDropped();
    powerCuts();
    clear();
    rmdir(folder.c_str());
    if (failures) {
        fprintf(stderr, "proxy-password-test: %d failed\n", failures);
        return 1;
    }
    printf("proxy-password-test: ok\n");
    return 0;
}
