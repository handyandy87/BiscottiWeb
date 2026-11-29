// AdBlock.h on the Mac or Linux: the switch, the list checks over files written here, the row's
// note and adblock-log.txt's lines.

#include "../src/OwnText.h"

#include "AdBlock.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <unistd.h>

using namespace BiscottiWeb;

static int failures = 0;
#define CHECK(condition)                                                     \
    do {                                                                     \
        if (!(condition)) {                                                  \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                      \
        }                                                                    \
    } while (0)

static std::string folder;

static std::string writeList(const std::string& name, const std::string& contents)
{
    std::string path = folder + "/" + name;
    FILE* file = fopen(path.c_str(), "wb");
    fwrite(contents.data(), 1, contents.size(), file);
    fclose(file);
    return path;
}

static void switches()
{
    CHECK(adBlockSwitch(nullptr) == AdBlockSwitch::Settings);
    CHECK(adBlockSwitch("0") == AdBlockSwitch::Settings);
    CHECK(adBlockSwitch("") == AdBlockSwitch::Settings);
    CHECK(adBlockSwitch("1") == AdBlockSwitch::On);
    CHECK(adBlockSwitch("off") == AdBlockSwitch::Off);
    CHECK(!adBlockWanted(AdBlockSwitch::Settings, false));
    CHECK(adBlockWanted(AdBlockSwitch::Settings, true));
    CHECK(adBlockWanted(AdBlockSwitch::On, false));
    CHECK(!adBlockWanted(AdBlockSwitch::Off, true));
}

static void lists()
{
    uint64_t size = 1;
    CHECK(checkAdList(folder + "/none.txt", size) == AdListState::Missing);
    CHECK(size == 0);
    CHECK(checkAdList(writeList("empty.txt", ""), size) == AdListState::Missing);
    CHECK(checkAdList(writeList("good.txt", "[Adblock Plus 2.0]\n! Title: test\n||ads.example^\n"), size) == AdListState::Usable);
    CHECK(size == 48);
    // Windows line ends and a byte order mark.
    CHECK(checkAdList(writeList("crlf.txt", "\xEF\xBB\xBF[Adblock Plus 2.0]\r\n\r\n/banner/*\r\n"), size) == AdListState::Usable);
    // Comments and a header and nothing else.
    CHECK(checkAdList(writeList("comments.txt", "[Adblock Plus 2.0]\n! only comments\n\n   \n"), size) == AdListState::NotAList);
    // A binary file.
    CHECK(checkAdList(writeList("binary.txt", std::string("PK\x03\x04\0\0||x^\n", 12)), size) == AdListState::NotAList);
    // A folder named like the list.
    std::string dir = folder + "/dir.txt";
    mkdir(dir.c_str(), 0755);
    CHECK(checkAdList(dir, size) == AdListState::Missing);

    // One byte over the bound, made sparse past the first 8 KiB of rules so the test writes almost
    // nothing, and the bound itself.
    std::string rules;
    while (rules.size() < 8192)
        rules += "||ads" + std::to_string(rules.size()) + ".example^\n";
    std::string huge = writeList("huge.txt", rules);
    CHECK(!truncate(huge.c_str(), static_cast<off_t>(kAdBlockListMaxBytes + 1)));
    CHECK(checkAdList(huge, size) == AdListState::TooBig);
    CHECK(size == kAdBlockListMaxBytes + 1);
    CHECK(!truncate(huge.c_str(), static_cast<off_t>(kAdBlockListMaxBytes)));
    CHECK(checkAdList(huge, size) == AdListState::Usable);
    CHECK(adListStateFor(true, kAdBlockListMaxBytes + 1, "||x^") == AdListState::TooBig);
}

static void notes()
{
    CHECK(adBlockNote(true, AdListState::Missing, 0) == ownText("Own_AdList_None"));
    CHECK(adBlockNote(false, AdListState::Missing, 0) == ownText("Own_AdList_None"));
    CHECK(adBlockNote(true, AdListState::Loaded, 0) == ownText("Own_AdList_Blocked", { "0" }));
    CHECK(adBlockNote(true, AdListState::Loaded, 12) == ownText("Own_AdList_Blocked", { "12" }));
    CHECK(adBlockNote(false, AdListState::Loaded, 12) == ownText("Own_Common_Off"));
    CHECK(adBlockNote(true, AdListState::Loading, 0) == ownText("Own_AdList_Reading"));
    CHECK(adBlockNote(true, AdListState::TooBig, 0) == ownText("Own_AdList_OverLimit"));
    CHECK(!adBlockUsable(AdListState::Missing));
    CHECK(!adBlockUsable(AdListState::TooBig));
    CHECK(!adBlockUsable(AdListState::NotAList));
    CHECK(adBlockUsable(AdListState::Usable));
    CHECK(adBlockUsable(AdListState::Loaded));
}

static void log()
{
    CHECK(adLogHost("https://user:pw@www.example.com:8443/path/page?q=secret#frag") == "www.example.com");
    CHECK(adLogHost("http://example.org") == "example.org");
    CHECK(adLogHost("http://[::1]:80/x") == "[::1]");
    CHECK(adLogHost("data:text/html,hi") == "");
    CHECK(adLogHost("about:blank") == "");

    AdBlockLog log;
    log.add(1.5, "https://news.example/story?id=42", 7);
    log.add(2, "data:text/html,x", 3);
    CHECK(log.size() == 1);
    CHECK(log.text().find("1.5 news.example 7\n") != std::string::npos);
    CHECK(log.text().find("story") == std::string::npos);
    CHECK(log.text().find("42") == std::string::npos);
    for (int i = 0; i < 150; ++i)
        log.add(i, "https://site" + std::to_string(i) + ".example/", i);
    CHECK(log.size() == kAdBlockLogLines);
    CHECK(log.text().find("site49.example") == std::string::npos);
    CHECK(log.text().find("site149.example 149") != std::string::npos);
}

int main()
{
    char base[] = "/tmp/adblock-test.XXXXXX";
    const char* made = mkdtemp(base);
    if (!made)
        return 1;
    folder = made;
    switches();
    lists();
    notes();
    log();
    std::string clean = "rm -rf '" + folder + "'";
    if (system(clean.c_str()))
        fprintf(stderr, "couldn't remove %s\n", folder.c_str());
    if (failures) {
        fprintf(stderr, "adblock-test: %d failed\n", failures);
        return 1;
    }
    printf("adblock-test: ok\n");
    return 0;
}
