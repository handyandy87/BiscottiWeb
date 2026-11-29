// Settings.h's file and agents. settings.txt is a first line naming the format, then a line for each
// setting with its name and value between a tab. Backslashes, tabs and line breaks in values are
// written as \\, \t and \n. Names it doesn't know are skipped, so an older build reads a newer file.

#include "Settings.h"
#include "OwnText.h"
#include "Messages.h"

#include "CardFile.h"

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <functional>
#include <memory>
#include <sys/stat.h>
#include <utility>
#include <wiiucompat.h>

namespace BiscottiWeb {

namespace {

const char* const kFormat = "Biscotti Web settings 1";

struct UserAgentChoice {
    const char* name;
    const char* agent;
};

// The console browser's own list, the same names and agents with the same fills, after the default.
const UserAgentChoice kUserAgents[kUserAgentCount] = {
    { "Own_UserAgent_Default", "" },
    { "Config_UserAgent_DefaultText", "Mozilla/5.0 (Nintendo WiiU) AppleWebKit/536.30 (KHTML, like Gecko) NX/3.0.4.2.13 NintendoBrowser/4.3.2.11274.<region>" },
    { "Own_UserAgent_Wii", "Opera/9.30 (Nintendo Wii; U; ; 3642; <lang>)" },
    { "Own_UserAgent_3DS", "Mozilla/5.0 (Nintendo 3DS; U; ; <lang>) Version/1.7552.<region>" },
    { "Own_UserAgent_Android",
        "Mozilla/5.0 (Linux; U; Android 4.2.2; <lang>-<country>; Galaxy Nexus Build/JDQ39) AppleWebKit/534.30 (KHTML, like Gecko) "
        "Version/4.0 Mobile Safari/534.30" },
    { "Own_UserAgent_AndroidTablet",
        "Mozilla/5.0 (Linux; Android 4.2.2; Nexus 7 Build/JDQ39) AppleWebKit/537.22 (KHTML, like Gecko) Chrome/25.0.1364.169 "
        "Safari/537.22" },
    { "Own_UserAgent_Chrome", "Mozilla/5.0 (Windows NT 6.1; WOW64) AppleWebKit/537.31 (KHTML, like Gecko) Chrome/26.0.1410.64 Safari/537.31" },
    { "Own_UserAgent_Firefox", "Mozilla/5.0 (Windows NT 6.1; WOW64; rv:21.0) Gecko/20100101 Firefox/21.0" },
    { "Own_UserAgent_IE", "Mozilla/5.0 (compatible; MSIE 10.0; Windows NT 6.2; Trident/6.0)" },
    { "Own_UserAgent_IETouch", "Mozilla/5.0 (compatible; MSIE 10.0; Windows NT 6.2; Trident/6.0; Touch)" },
    { "Own_UserAgent_IPad",
        "Mozilla/5.0 (iPad; CPU OS 6_1_3 like Mac OS X) AppleWebKit/536.26 (KHTML, like Gecko) Version/6.0 Mobile/10B329 "
        "Safari/8536.25" },
    { "Own_UserAgent_IPhone",
        "Mozilla/5.0 (iPhone; CPU iPhone OS 6_1_3 like Mac OS X) AppleWebKit/536.26 (KHTML, like Gecko) Version/6.0 "
        "Mobile/10B329 Safari/8536.25" },
    { "Own_UserAgent_Safari", "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_8_3) AppleWebKit/536.29.13 (KHTML, like Gecko) Version/6.0.4 Safari/536.29.13" },
};

std::string escape(const std::string& text)
{
    std::string out;
    for (char character : text) {
        switch (character) {
        case '\\':
            out += "\\\\";
            break;
        case '\t':
            out += "\\t";
            break;
        case '\n':
            out += "\\n";
            break;
        case '\r':
            break;
        default:
            out += character;
        }
    }
    return out;
}

std::string unescape(const std::string& text)
{
    std::string out;
    for (size_t at = 0; at < text.size(); ++at) {
        if (text[at] != '\\' || at + 1 == text.size()) {
            out += text[at];
            continue;
        }
        char next = text[++at];
        out += next == 't' ? '\t' : next == 'n' ? '\n' : next;
    }
    return out;
}

std::string trimmed(const std::string& text)
{
    size_t first = text.find_first_not_of(" \t");
    if (first == std::string::npos)
        return { };
    return text.substr(first, text.find_last_not_of(" \t") + 1 - first);
}

// Runs work on the SD card writer, after everything handed to it before.
void onWriter(std::function<void()> work)
{
    wiiu_writer_call([](void* context) {
        std::unique_ptr<std::function<void()>> job(static_cast<std::function<void()>*>(context));
        (*job)();
    }, new std::function<void()>(std::move(work)));
}

const char* engineName(SearchEngine engine)
{
    switch (engine) {
    case SearchEngine::Google:
        return "google";
    case SearchEngine::Yahoo:
        return "yahoo";
    default:
        return "";
    }
}

// The proxy's lines in settings.txt, without its password.
std::string proxyLines(const ProxySettings& proxy)
{
    std::string lines = std::string("proxy\t") + (proxy.use ? "1" : "0") + "\n";
    lines += "proxy.server\t" + escape(proxy.server) + "\n";
    lines += "proxy.port\t" + escape(proxy.port) + "\n";
    lines += std::string("proxy.authentication\t") + (proxy.useAuthentication ? "1" : "0") + "\n";
    lines += "proxy.user\t" + escape(proxy.user) + "\n";
    return lines;
}

void replaceAll(std::string& text, const std::string& from, const std::string& to)
{
    for (size_t at = text.find(from); at != std::string::npos; at = text.find(from, at + to.size()))
        text.replace(at, from.size(), to);
}

} // namespace

SettingsStore::SettingsStore(std::string folder)
    : m_folder(std::move(folder))
{
}

std::string SettingsStore::path() const
{
    return m_folder + "/settings.txt";
}

bool SettingsStore::load()
{
    reset();
    // A save that got cut off left settings.txt.new.
    wiiu_recover_file(path().c_str());
    std::string text;
    if (!Present::readFile(path(), text, SIZE_MAX))
        return false;
    // A hand edit may have left a byte order mark and CRLF line ends, which read the same.
    size_t at = text.compare(0, 3, "\xEF\xBB\xBF") ? 0 : 3;
    bool first = true;
    while (at < text.size()) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos)
            end = text.size();
        std::string line = text.substr(at, end - at);
        at = end + 1;
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (first) {
            first = false;
            if (line != kFormat)
                return false;
            continue;
        }
        size_t tab = line.find('\t');
        if (tab == std::string::npos)
            continue;
        std::string name = line.substr(0, tab);
        std::string value = unescape(line.substr(tab + 1));
        ProxySettings& proxy = m_values.proxy;
        if (name == "engine")
            m_values.engine = value == "google" ? SearchEngine::Google : value == "yahoo" ? SearchEngine::Yahoo : SearchEngine::Unset;
        else if (name == "proxy")
            proxy.use = value == "1";
        else if (name == "proxy.server")
            proxy.server = value;
        else if (name == "proxy.port")
            proxy.port = value;
        else if (name == "proxy.authentication")
            proxy.useAuthentication = value == "1";
        else if (name == "proxy.user")
            proxy.user = value;
        else if (name == "proxy.password")
            proxy.password = m_oldPassword = value;
        else if (name == "drag.invert")
            m_values.dragInvert = value == "1";
        else if (name == "imageshare.url")
            m_values.imageShareUrl = trimmed(value);
        else if (name == "logins.save")
            m_values.saveLogins = value != "0";
        else if (name == "adblock")
            m_values.blockAds = value == "1";
        else if (name == "adblock.trackers")
            m_values.blockTrackers = value == "1";
    }
    m_card->lines = proxyLines(m_values.proxy);
    return true;
}

bool SettingsStore::save(std::shared_ptr<const std::atomic<bool>> sealed) const
{
    std::string head = std::string(kFormat) + "\n";
    head += std::string("engine\t") + engineName(m_values.engine) + "\n";
    std::string proxy = proxyLines(m_values.proxy);
    std::string contents = std::string("drag.invert\t") + (m_values.dragInvert ? "1" : "0") + "\n";
    contents += "imageshare.url\t" + escape(m_values.imageShareUrl) + "\n";
    contents += std::string("logins.save\t") + (m_values.saveLogins ? "1" : "0") + "\n";
    contents += std::string("adblock\t") + (m_values.blockAds ? "1" : "0") + "\n";
    contents += std::string("adblock.trackers\t") + (m_values.blockTrackers ? "1" : "0") + "\n";
    std::string old;
    if (!m_oldPassword.empty() && !m_moved->load())
        old = "proxy.password\t" + escape(m_oldPassword) + "\n";
    // Saved through settings.txt.new, so a save that gets cut off leaves the old file whole.
    onWriter([folder = m_folder, path = path(), head = std::move(head), proxy = std::move(proxy), contents = std::move(contents),
                 old = std::move(old), sealed = std::move(sealed), moved = m_moved, failed = m_saveFailed, card = m_card] {
        if (sealed) {
            if (!sealed->load()) {
                card->held = true;
                failed->store(true);
                return;
            }
            moved->store(true);
            card->held = false;
        }
        const std::string& lines = card->held ? card->lines : proxy;
        std::string text = head + lines + contents + (moved->load() ? std::string() : old);
        mkdir(folder.c_str(), 0777);
        if (wiiu_save_file(path.c_str(), text.data(), text.size()) && wiiu_save_file(path.c_str(), text.data(), text.size()))
            failed->store(true);
        else
            card->lines = lines;
    });
    return true;
}

void SettingsStore::reset()
{
    m_values = { };
    m_oldPassword.clear();
    m_moved = std::make_shared<std::atomic<bool>>(false);
    m_card = std::make_shared<CardProxy>();
    m_card->lines = proxyLines(m_values.proxy);
}

void SettingsStore::forgetOldPassword()
{
    m_oldPassword.clear();
}

std::string userAgentName(int choice)
{
    if (choice == kWiiUUserAgent)
        return stockText("Config_UserAgent_DefaultText");
    return choice >= 0 && choice < kUserAgentCount ? ownText(kUserAgents[choice].name) : "";
}

std::string userAgent(int choice, const std::string& lang, const std::string& country, const std::string& region)
{
    if (choice < 0 || choice >= kUserAgentCount)
        return { };
    std::string lowerCountry = country;
    for (char& character : lowerCountry)
        character = static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    std::string agent = kUserAgents[choice].agent;
    replaceAll(agent, "<lang>", lang);
    replaceAll(agent, "<country>", lowerCountry);
    replaceAll(agent, "<region>", region);
    return agent;
}

std::string agentToSend(int choice, const std::string& lang, const std::string& country, const std::string& region,
    const std::string& engineAgent)
{
    return choice == kDefaultUserAgent ? engineAgent : userAgent(choice, lang, country, region);
}

std::string stockUserAgent(const std::string& region)
{
    return userAgent(kWiiUUserAgent, "", "", region);
}

std::vector<std::string> acceptLanguages(const std::string& lang, const std::string& region)
{
    if (region != "US" && region != "JP")
        return { lang };
    return { lang + "-" + region, lang };
}

} // namespace BiscottiWeb
