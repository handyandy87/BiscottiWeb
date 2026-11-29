// Run with the folder of the message packs: messages-test <vendor/messages>

#include "StockMessages.h"
#include "../src/OwnText.h"

using namespace BiscottiWeb;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

int main(int argc, char** argv)
{
    CHECK(messagePackName("en", "US") == "US_English");
    CHECK(messagePackName("en", "EU") == "EU_English");
    CHECK(messagePackName("en", "JP") == "US_English");
    CHECK(messagePackName("fr", "US") == "US_French");
    CHECK(messagePackName("fr", "EU") == "EU_French");
    CHECK(messagePackName("de", "US") == "EU_German");
    CHECK(messagePackName("ru", "EU") == "EU_Russian");
    CHECK(messagePackName("ja", "JP") == "JP_Japanese");
    CHECK(messagePackName("ko", "EU") == "EU_English");
    CHECK(messagePackName("ko", "JP") == "JP_Japanese");
    CHECK(messagePackName("ko", "US") == "US_English");
    CHECK(fillText("%ls %s %d %04d \x0e", { "name", "word", "12", "7", "Mii" }) == "name word 12 0007 Mii");
    CHECK(fillText("%03d %02d %ls", { "abc", "123" }) == "abc 123 ");
    CHECK(fillText("%% %q %", {}) == "% %q %");
    CHECK(fillText("%s", { "%d" }) == "%d");
    CHECK(fillText("%s", { "one", "two" }) == "one");

    CHECK(ownText("Own_History_Today") == "Today");
    CHECK(ownText("Missing_Own_Label") == "Missing_Own_Label");
    CHECK(ownText("Own_Dialog_AnotherTabHost", { "example.com", "Page text %d" })
        == "Another tab, example.com:\nPage text %d");
    CHECK(ownText("Own_Dialog_AnotherTab", {}) == "Another tab:\n");
    CHECK(ownText("Own_History_Today", { "unused" }) == "Today");
    setOwnTextPack("EU_English");
    CHECK(ownText("Own_AdList_Canceled") == "Update cancelled");
    CHECK(ownText("Own_History_Today") == "Today");
    CHECK(ownText("Missing_Own_Label") == "Missing_Own_Label");
    setOwnTextPack("US_English");
    CHECK(ownText("Own_AdList_Canceled") == "Update canceled");
    static const struct {
        const char* pack;
        const char* today;
    } ownPacks[] = {
        { "EU_Dutch", "Vandaag" },
        { "EU_French", "Aujourd'hui" },
        { "EU_German", "Heute" },
        { "EU_Italian", "Oggi" },
        { "EU_Portuguese", "Hoje" },
        { "EU_Russian", "Сегодня" },
        { "EU_Spanish", "Hoy" },
        { "JP_Japanese", "今日" },
        { "US_French", "Aujourd'hui" },
        { "US_Portuguese", "Hoje" },
        { "US_Spanish", "Hoy" },
    };
    for (const auto& pack : ownPacks) {
        setOwnTextPack(pack.pack);
        CHECK(ownText("Own_History_Today") == pack.today);
        CHECK(ownText("Missing_Own_Label") == "Missing_Own_Label");
    }
    setOwnTextPack("EU_French");
    CHECK(ownText("Own_Dialog_AnotherTabHost", { "example.com", "Texte %d" })
        == "Autre onglet, example.com :\nTexte %d");
    setOwnTextPack("unknown");
    CHECK(ownText("Own_History_Today") == "Today");
    setOwnTextPack("JP_Japanese");
    setOwnTextPack("US_English");
    CHECK(ownText("Own_History_Today") == "Today");
    auto& messages = Messages::active();
    CHECK(!messages.load("nonsense", {}));
    CHECK(stockText("Config_Title") == "Config_Title");
    if (argc < 2) {
        printf("messages-test: no folder given, pack checks skipped\n");
        return failures != 0;
    }
    const std::string folder = argv[1];
    auto english = readMessagePack(folder + "/US_English.msbt");
    auto french = readMessagePack(folder + "/US_French.msbt");
    auto german = readMessagePack(folder + "/EU_German.msbt");
    if (english.empty() || french.empty() || german.empty()) {
        printf("messages-test: private packs missing, pack checks skipped\n");
        return failures != 0;
    }
    std::map<std::string, std::string> en, fr, de;
    CHECK(parseMsbt(english, en));
    CHECK(parseMsbt(french, fr));
    CHECK(parseMsbt(german, de));
    CHECK(en.size() == 302);
    CHECK(en.at("Bookmark_Title").find('\x0e') != std::string::npos);
    CHECK(en.at("Bookmark_Title").find('\0') == std::string::npos);
    CHECK(messages.load(english, french));
    CHECK(messages.englishSize() == en.size());
    CHECK(messages.localSize() == fr.size());
    CHECK(stockText("Config_Title") == fr.at("Config_Title"));
    CHECK(ownText("Own_History_Today") == "Today");
    CHECK(stockText("Config_Title") != en.at("Config_Title"));
    CHECK(stockText("Missing_Test_Label") == "Missing_Test_Label");
    CHECK(stockText("Bookmark_Title", { "Mika" }) == fillText(fr.at("Bookmark_Title"), { "Mika" }));
    CHECK(stockText("Config_Engine_Selected", { "Google" }) == fillText(fr.at("Config_Engine_Selected"), { "Google" }));
    auto partial = french;
    auto labelAt = partial.find("Config_Title");
    CHECK(labelAt != std::string::npos);
    partial[labelAt] = 'X';
    CHECK(messages.load(english, partial));
    CHECK(stockText("Config_Title") == en.at("Config_Title"));
    CHECK(stockText("Dialog_Ok") == fr.at("Dialog_Ok"));
    CHECK(messages.load(english, french));
    CHECK(errorCodeText(302) == fr.at("ErrorMessage_TitlePrefix") + fillText(fr.at("ErrorMessage_TitleCode"), { "112", "302" }));
    CHECK(messages.load(english, german));
    CHECK(errorCodeText(302) == de.at("ErrorMessage_TitlePrefix") + fillText(de.at("ErrorMessage_TitleCode"), { "112", "302" }));
    CHECK(errorCodeText(302).find("112-0302") != std::string::npos);
    CHECK(messages.load(english, english));
    CHECK(messages.localSize() == 0);
    CHECK(stockText("Config_Title") == en.at("Config_Title"));
    CHECK(messages.load(english, "invalid"));
    CHECK(stockText("Config_Title") == en.at("Config_Title"));
    CHECK(!messages.load("invalid", french));
    CHECK(messages.englishSize() == 0 && messages.localSize() == 0);
    CHECK(stockText("Config_Title") == "Config_Title");
    printf(failures ? "messages-test: %d failed\n" : "messages-test: all passed\n", failures);
    return failures != 0;
}
