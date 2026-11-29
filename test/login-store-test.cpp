// Mac checks for LoginStore.cpp: what a submitted login gets asked, the limits, the records' bytes,
// and logins.bin sealed so its bytes show none of what's in it and don't open with other key
// material, after a changed byte, or cut short.

#include "../src/LoginStore.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <string>
#include <sys/stat.h>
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

// The SD card writer, run in place. proxy-password-test.cpp runs one that waits.
extern "C" void wiiu_writer_call(void (*work)(void*), void* context)
{
    work(context);
}

// Set, every save fails as a full card's would.
static bool failSaves = false;

// Writes path.new and renames it over path, as the console's does.
extern "C" int wiiu_save_file(const char* path, const void* data, size_t length)
{
    if (failSaves)
        return -1;
    std::string partial = std::string(path) + ".new";
    FILE* file = fopen(partial.c_str(), "wb");
    if (!file)
        return -1;
    bool ok = fwrite(data, 1, length, file) == length;
    ok = fclose(file) == 0 && ok;
    if (!ok || rename(partial.c_str(), path)) {
        unlink(partial.c_str());
        return -1;
    }
    return 0;
}

extern "C" int wiiu_recover_file(const char*)
{
    return 0;
}

static std::string folder;
const char* const kKey = "console one";

static std::string fileBytes()
{
    std::string bytes;
    FILE* file = fopen((folder + "/logins.bin").c_str(), "rb");
    if (!file)
        return bytes;
    char buffer[4096];
    size_t read;
    while ((read = fread(buffer, 1, sizeof(buffer), file)) > 0)
        bytes.append(buffer, read);
    fclose(file);
    return bytes;
}

static void writeBytes(const std::string& bytes)
{
    wiiu_save_file((folder + "/logins.bin").c_str(), bytes.data(), bytes.size());
}

// The files logins.bin was set aside as.
static std::vector<std::string> setAsideFiles()
{
    std::vector<std::string> names;
    if (DIR* directory = opendir(folder.c_str())) {
        while (dirent* entry = readdir(directory)) {
            if (!strncmp(entry->d_name, "logins-unopened-", 16))
                names.push_back(folder + "/" + entry->d_name);
        }
        closedir(directory);
    }
    return names;
}

static std::string bytesOf(const std::string& path)
{
    std::string bytes;
    if (FILE* file = fopen(path.c_str(), "rb")) {
        char buffer[4096];
        size_t read;
        while ((read = fread(buffer, 1, sizeof(buffer), file)) > 0)
            bytes.append(buffer, read);
        fclose(file);
    }
    return bytes;
}

static void clearSetAside()
{
    for (const std::string& name : setAsideFiles())
        unlink(name.c_str());
}

static void offers()
{
    LoginRecords records;
    CHECK(offerFor(records, "a.example", "me", "pw") == LoginOffer::Save);
    CHECK(offerFor(records, "", "me", "pw") == LoginOffer::Unsaveable);
    CHECK(offerFor(records, "a.example", "me", "") == LoginOffer::Unsaveable);
    CHECK(offerFor(records, "a.example", "me", std::string(kMaxLoginField + 1, 'x')) == LoginOffer::Unsaveable);
    CHECK(remember(records, "a.example", "me", "pw"));
    CHECK(offerFor(records, "a.example", "me", "pw") == LoginOffer::None);
    CHECK(offerFor(records, "a.example", "me", "new") == LoginOffer::Update);
    // Another user on the same site is a new login.
    CHECK(offerFor(records, "a.example", "you", "pw") == LoginOffer::Save);
    CHECK(remember(records, "a.example", "me", "new"));
    CHECK(records.logins.size() == 1);
    CHECK(records.logins[0].password == "new");

    // The most recently used fills.
    CHECK(remember(records, "b.example", "b", "1"));
    CHECK(remember(records, "a.example", "you", "2"));
    const SavedLogin* login = loginFor(records, "a.example");
    CHECK(login && login->user == "you");
    touch(records, "b.example");
    CHECK(records.logins[0].origin == "b.example");
    CHECK(!loginFor(records, "c.example"));

    neverFor(records, "a.example");
    CHECK(!loginFor(records, "a.example"));
    CHECK(records.logins.size() == 1);
    CHECK(offerFor(records, "a.example", "me", "pw") == LoginOffer::Never);
    neverFor(records, "a.example");
    CHECK(records.never.size() == 1);
    // Saving for a site takes it off the never list.
    CHECK(remember(records, "a.example", "me", "pw"));
    CHECK(records.never.empty());
}

static void limits()
{
    LoginRecords records;
    for (size_t at = 0; at < kMaxSavedLogins + 5; ++at)
        CHECK(remember(records, "h" + std::to_string(at), "u", "p"));
    CHECK(records.logins.size() == kMaxSavedLogins);
    CHECK(records.logins.front().origin == "h" + std::to_string(kMaxSavedLogins + 4));
    // The oldest went.
    CHECK(!loginFor(records, "h0"));
    for (size_t at = 0; at < kMaxNeverOrigins + 5; ++at)
        neverFor(records, "n" + std::to_string(at));
    CHECK(records.never.size() == kMaxNeverOrigins);
    CHECK(records.never.front() == "n" + std::to_string(kMaxNeverOrigins + 4));
}

static void bytes()
{
    LoginRecords records;
    remember(records, "a.example", "me", "tab\there\nand\\");
    remember(records, "b.example", "", "only password");
    neverFor(records, "c.example");
    records.proxyPassword = "proxy pw";
    std::string encoded = encodeLogins(records);
    LoginRecords back;
    CHECK(decodeLogins(encoded, back));
    CHECK(back == records);

    LoginRecords none;
    CHECK(decodeLogins(encodeLogins(none), back));
    CHECK(back.empty());

    // Anything cut off, with a stray byte or an unknown type doesn't decode, and leaves nothing.
    CHECK(!decodeLogins(encoded.substr(0, encoded.size() - 1), back));
    CHECK(back.empty());
    CHECK(!decodeLogins(encoded + "L", back));
    CHECK(!decodeLogins(encoded + "X", back));
    CHECK(!decodeLogins("Biscotti Web logins 2\n", back));
    CHECK(!decodeLogins("", back));
    std::string twoProxies = encodeLogins(records) + "P" + std::string("\0\1x", 3);
    CHECK(!decodeLogins(twoProxies, back));
}

static bool contains(const std::string& haystack, const std::string& needle)
{
    return haystack.find(needle) != std::string::npos;
}

static void sealing()
{
    uint8_t salt[kLoginSaltSize] = { 1, 2, 3 };
    uint8_t nonce[kLoginNonceSize] = { 4, 5, 6 };
    std::string plain = "Biscotti Web logins 1\nsecret words";
    std::string sealed;
    CHECK(sealLogins(plain, kKey, salt, nonce, sealed));
    CHECK(sealed.size() == 4 + 1 + kLoginSaltSize + kLoginNonceSize + plain.size() + 16);
    CHECK(sealed.compare(0, 4, "BSCL") == 0);
    CHECK(!contains(sealed, "secret"));
    CHECK(!contains(sealed, "Biscotti Web"));
    std::string opened;
    CHECK(openLogins(sealed, kKey, opened));
    CHECK(opened == plain);
    CHECK(!openLogins(sealed, "console two", opened));
    CHECK(opened.empty());
    CHECK(!openLogins(sealed, "", opened));
    CHECK(!sealLogins(plain, "", salt, nonce, sealed));
    CHECK(sealLogins(plain, kKey, salt, nonce, sealed));
    // A changed byte anywhere, header included, and the file doesn't open.
    for (size_t at = 0; at < sealed.size(); ++at) {
        std::string changed = sealed;
        changed[at] ^= 0x01;
        if (openLogins(changed, kKey, opened)) {
            fprintf(stderr, "opened with byte %zu changed\n", at);
            ++failures;
            break;
        }
    }
    CHECK(!openLogins(sealed.substr(0, sealed.size() - 1), kKey, opened));
    CHECK(!openLogins(sealed.substr(0, 20), kKey, opened));
    // Another salt is another key, so the same records seal to other bytes.
    uint8_t otherSalt[kLoginSaltSize] = { 9 };
    std::string other;
    CHECK(sealLogins(plain, kKey, otherSalt, nonce, other));
    CHECK(other.substr(33) != sealed.substr(33));
}

static void store()
{
    unlink((folder + "/logins.bin").c_str());
    {
        LoginStore logins(folder, kKey);
        CHECK(logins.load() == LoginStore::Loaded::Missing);
        remember(logins.records(), "https://a.example", "mika", "hunter2-password");
        logins.records().proxyPassword = "proxy-secret";
        CHECK(logins.save());
    }
    std::string bytes = fileBytes();
    CHECK(!bytes.empty());
    for (const char* plain : { "a.example", "mika", "hunter2-password", "proxy-secret", "Biscotti Web" })
        CHECK(!contains(bytes, plain));
    {
        LoginStore logins(folder, kKey);
        CHECK(logins.load() == LoginStore::Loaded::Opened);
        const SavedLogin* login = loginFor(logins.records(), "https://a.example");
        CHECK(login && login->user == "mika" && login->password == "hunter2-password");
        CHECK(logins.records().proxyPassword == "proxy-secret");
        // Each save seals with a new salt and nonce.
        CHECK(logins.save());
        CHECK(fileBytes() != bytes);
    }
    {
        LoginStore other(folder, "console two");
        CHECK(other.load() == LoginStore::Loaded::Unopened);
        CHECK(other.records().empty());
        CHECK(!fileBytes().empty());
    }
    {
        LoginStore none(folder, "");
        CHECK(none.load() == LoginStore::Loaded::NoKey);
        CHECK(none.keepsUnopened());
        CHECK(!none.save());
    }
    {
        std::string damaged = fileBytes();
        damaged[damaged.size() / 2] ^= 0x40;
        writeBytes(damaged);
        LoginStore logins(folder, kKey);
        CHECK(logins.load() == LoginStore::Loaded::Unopened);
    }
    {
        LoginStore logins(folder, kKey);
        logins.load();
        remember(logins.records(), "https://a.example", "mika", "pw");
        neverFor(logins.records(), "https://b.example");
        logins.records().proxyPassword = "proxy-secret";
        CHECK(logins.save());
        // Delete All keeps the proxy's password.
        logins.deleteAll();
        CHECK(logins.records().logins.empty());
        CHECK(logins.records().never.empty());
        LoginStore again(folder, kKey);
        CHECK(again.load() == LoginStore::Loaded::Opened);
        CHECK(again.records().logins.empty());
        CHECK(again.records().proxyPassword == "proxy-secret");
        // With no proxy password the file goes.
        again.records().proxyPassword.clear();
        remember(again.records(), "https://a.example", "mika", "pw");
        CHECK(again.save());
        again.deleteAll();
        CHECK(fileBytes().empty());
        CHECK(access((folder + "/logins.bin").c_str(), F_OK) != 0);
        // Reset takes everything.
        again.records().proxyPassword = "proxy-secret";
        CHECK(again.save());
        again.reset();
        CHECK(again.records().empty());
        CHECK(access((folder + "/logins.bin").c_str(), F_OK) != 0);
    }
}

// Logins are kept by the form's whole origin, and a bare host from an older file only fills over
// https on the default port.
static void origins()
{
    CHECK(loginOriginOk("https://a.example"));
    CHECK(loginOriginOk("https://a.example:8443"));
    CHECK(!loginOriginOk("http://a.example"));
    CHECK(!loginOriginOk("https://"));
    CHECK(!loginOriginOk("null"));
    CHECK(!loginOriginOk(""));
    CHECK(!loginOriginOk("file://"));
    CHECK(!loginOriginOk("https://a.example/path"));
    CHECK(loginOriginIsPages("https://a.example", "https://a.example/login?next=/"));
    CHECK(loginOriginIsPages("https://a.example:8443", "https://a.example:8443"));
    CHECK(loginOriginIsPages("https://a.example", "https://user:pw@a.example/#top"));
    CHECK(!loginOriginIsPages("https://b.example", "https://a.example/"));
    CHECK(!loginOriginIsPages("https://a.example", "https://a.example:8443/"));
    CHECK(!loginOriginIsPages("https://a.example", "http://a.example/"));
    CHECK(!loginOriginIsPages("https://a.example", "about:blank"));

    LoginRecords records;
    remember(records, "https://a.example", "me", "pw");
    CHECK(!loginFor(records, "http://a.example"));
    CHECK(!loginFor(records, "https://a.example:8443"));
    CHECK(!loginFor(records, "https://b.a.example"));
    CHECK(loginFor(records, "https://a.example"));

    LoginRecords old;
    old.logins = { { "a.example", "me", "1" }, { "https://a.example", "me", "2" }, { "b.example", "b", "3" },
        { "https://c.example:8443", "c", "4" }, { std::string(kMaxLoginField, 'x'), "d", "5" } };
    old.never = { "n.example", "https://n.example", "https://m.example" };
    old.proxyPassword = "proxy";
    upgradeHostOnly(old);
    CHECK(old.logins.size() == 3);
    CHECK(old.logins.size() == 3 && old.logins[0] == (SavedLogin { "https://a.example", "me", "1" }));
    CHECK(old.logins.size() == 3 && old.logins[1].origin == "https://b.example");
    CHECK(old.logins.size() == 3 && old.logins[2].origin == "https://c.example:8443");
    CHECK((old.never == std::vector<std::string> { "https://n.example", "https://m.example" }));
    CHECK(old.proxyPassword == "proxy");
    // Its bytes decode again after the upgrade.
    LoginRecords back;
    CHECK(decodeLogins(encodeLogins(old), back) && back == old);

    // A file sealed with bare hosts loads upgraded.
    LoginRecords hostOnly;
    hostOnly.logins = { { "a.example", "mika", "pw" } };
    hostOnly.never = { "n.example" };
    uint8_t salt[kLoginSaltSize] = { 7 };
    uint8_t nonce[kLoginNonceSize] = { 8 };
    std::string sealed;
    CHECK(sealLogins(encodeLogins(hostOnly), kKey, salt, nonce, sealed));
    writeBytes(sealed);
    LoginStore logins(folder, kKey);
    CHECK(logins.load() == LoginStore::Loaded::Opened);
    CHECK(loginFor(logins.records(), "https://a.example"));
    CHECK(!loginFor(logins.records(), "http://a.example"));
    CHECK(!loginFor(logins.records(), "a.example"));
    CHECK(offerFor(logins.records(), "https://n.example", "u", "p") == LoginOffer::Never);
    CHECK(offerFor(logins.records(), "http://n.example", "u", "p") == LoginOffer::Save);
    unlink((folder + "/logins.bin").c_str());
}

// A logins.bin that doesn't open is set aside whole before anything takes its name, and never
// overwritten or removed.
static void unopened()
{
    clearSetAside();
    unlink((folder + "/logins.bin").c_str());
    {
        LoginStore logins(folder, kKey);
        logins.load();
        remember(logins.records(), "https://a.example", "mika", "pw");
        CHECK(logins.save());
    }
    const std::string original = fileBytes();
    {
        LoginStore other(folder, "console two");
        CHECK(other.load() == LoginStore::Loaded::Unopened);
        remember(other.records(), "https://b.example", "b", "pw2");
        CHECK(other.save());
        CHECK(other.takeSetAside());
        CHECK(!other.takeSetAside());
        CHECK(!other.takeSaveFailure());
        auto aside = setAsideFiles();
        CHECK(aside.size() == 1);
        CHECK(!aside.empty() && bytesOf(aside[0]) == original);
        // Only the first save sets aside: the next one replaces the file this console wrote.
        CHECK(other.save());
        CHECK(setAsideFiles().size() == 1);
        LoginStore again(folder, "console two");
        CHECK(again.load() == LoginStore::Loaded::Opened);
        CHECK(loginFor(again.records(), "https://b.example"));
        // The first console still opens the file set aside.
        writeBytes(aside.empty() ? std::string() : bytesOf(aside[0]));
        LoginStore first(folder, kKey);
        CHECK(first.load() == LoginStore::Loaded::Opened);
        CHECK(loginFor(first.records(), "https://a.example"));
    }
    clearSetAside();
    writeBytes(original);
    {
        // Delete All and Reset Save Data set it aside too.
        LoginStore other(folder, "console two");
        CHECK(other.load() == LoginStore::Loaded::Unopened);
        CHECK(other.keepsUnopened());
        other.deleteAll();
        CHECK(access((folder + "/logins.bin").c_str(), F_OK) != 0);
        CHECK(setAsideFiles().size() == 1);
        CHECK(other.keepsUnopened());
        clearSetAside();
        writeBytes(original);
        CHECK(other.load() == LoginStore::Loaded::Unopened);
        other.reset();
        CHECK(setAsideFiles().size() == 1);
        CHECK(!setAsideFiles().empty() && bytesOf(setAsideFiles()[0]) == original);
        // The one set aside is still there at the next start, which says so.
        LoginStore next(folder, "console two");
        CHECK(next.load() == LoginStore::Loaded::Missing);
        CHECK(next.keepsUnopened());
        clearSetAside();
        CHECK(next.load() == LoginStore::Loaded::Missing);
        CHECK(!next.keepsUnopened());
    }
    clearSetAside();
    writeBytes(original);
    {
        // No key: the file isn't read, and Delete All keeps it.
        LoginStore none(folder, "");
        CHECK(none.load() == LoginStore::Loaded::NoKey);
        none.deleteAll();
        CHECK(setAsideFiles().size() == 1);
    }
    clearSetAside();
    writeBytes(original);
    {
        // When it can't be set aside, nothing is written over it and the failure is told.
        LoginStore other(folder, "console two");
        CHECK(other.load() == LoginStore::Loaded::Unopened);
        remember(other.records(), "https://b.example", "b", "pw2");
        chmod(folder.c_str(), 0555);
        CHECK(other.save());
        chmod(folder.c_str(), 0755);
        CHECK(other.takeSaveFailure());
        CHECK(!other.takeSetAside());
        CHECK(fileBytes() == original);
        CHECK(setAsideFiles().empty());
        // It's still set aside on the next try.
        CHECK(other.save());
        CHECK(other.takeSetAside());
        CHECK(setAsideFiles().size() == 1);
    }
    clearSetAside();
    {
        // A save the card won't take is told.
        LoginStore logins(folder, kKey);
        logins.load();
        failSaves = true;
        CHECK(logins.save());
        failSaves = false;
        CHECK(logins.takeSaveFailure());
        CHECK(!logins.takeSaveFailure());
    }
    clearSetAside();
    writeBytes(original);
    {
        // One that's there and can't be read isn't missing: it's set aside whole, not replaced.
        chmod((folder + "/logins.bin").c_str(), 0);
        LoginStore logins(folder, kKey);
        CHECK(logins.load() == LoginStore::Loaded::Unopened);
        remember(logins.records(), "https://b.example", "b", "pw2");
        CHECK(logins.save());
        CHECK(logins.takeSetAside());
        auto aside = setAsideFiles();
        CHECK(aside.size() == 1);
        if (!aside.empty())
            chmod(aside[0].c_str(), 0644);
        CHECK(!aside.empty() && bytesOf(aside[0]) == original);
        LoginStore again(folder, kKey);
        CHECK(again.load() == LoginStore::Loaded::Opened);
        CHECK(loginFor(again.records(), "https://b.example"));
    }
    clearSetAside();
    writeBytes(original);
    {
        // An unopened one the card can't look at when the save runs isn't written over.
        LoginStore other(folder, "console two");
        CHECK(other.load() == LoginStore::Loaded::Unopened);
        remember(other.records(), "https://b.example", "b", "pw2");
        cardStatFails = "/logins.bin";
        CHECK(other.save());
        cardStatFails = "";
        CHECK(other.takeSaveFailure());
        CHECK(fileBytes() == original);
        CHECK(setAsideFiles().empty());
        CHECK(other.save());
        CHECK(other.takeSetAside());
    }
    clearSetAside();
    {
        // An empty one, as a first save cut off leaves, is missing: the next save replaces it.
        writeBytes("");
        LoginStore logins(folder, kKey);
        CHECK(logins.load() == LoginStore::Loaded::Missing);
        remember(logins.records(), "https://b.example", "b", "pw2");
        CHECK(logins.save());
        CHECK(!logins.takeSetAside());
        CHECK(setAsideFiles().empty());
        LoginStore again(folder, kKey);
        CHECK(again.load() == LoginStore::Loaded::Opened);
    }
    clearSetAside();
    {
        // One past 4 MiB doesn't open: the next save sets it aside whole, as with a damaged one.
        std::string big(4 * 1024 * 1024 + 1, 'x');
        writeBytes(big);
        LoginStore logins(folder, kKey);
        CHECK(logins.load() == LoginStore::Loaded::Unopened);
        CHECK(logins.keepsUnopened());
        remember(logins.records(), "https://b.example", "b", "pw2");
        CHECK(logins.save());
        CHECK(logins.takeSetAside());
        auto aside = setAsideFiles();
        CHECK(aside.size() == 1 && bytesOf(aside[0]) == big);
    }
    clearSetAside();
    CHECK(setAsideName("/f", 0, [](const std::string&) { return false; }) == "/f/logins-unopened-19700101-000000.bin");
    CHECK(setAsideName("/f", 86399, [](const std::string& name) { return name == "/f/logins-unopened-19700101-235959.bin"; })
        == "/f/logins-unopened-19700101-235959-2.bin");
}

int main()
{
    char tmpl[] = "/tmp/login-store-test-XXXXXX";
    const char* made = mkdtemp(tmpl);
    if (!made) {
        perror("mkdtemp");
        return 1;
    }
    folder = made;
    offers();
    limits();
    bytes();
    sealing();
    store();
    origins();
    unopened();
    clearSetAside();
    unlink((folder + "/logins.bin").c_str());
    rmdir(folder.c_str());
    if (failures) {
        fprintf(stderr, "login-store-test: %d failed\n", failures);
        return 1;
    }
    printf("login-store-test: ok\n");
    return 0;
}
