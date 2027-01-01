// What Settings keeps on the SD card, the search engine, the proxy, the drag's direction, whether logins are saved and whether ads are blocked, and the user agents Set User
// Agent picks from. The picked agent isn't kept, so every start is back on the console's own, as the
// console browser's confirm text says.

#pragma once

#include "UserFileAside.h"

#include <atomic>
#include <memory>
#include <string>
#include <vector>

namespace BiscottiWeb {

// Unset until one is picked, which asks on the first search.
enum class SearchEngine {
    Unset,
    Google,
    Yahoo,
};

struct ProxySettings {
    bool use { false };
    std::string server;
    // As typed, digits only from the keyboard, but nothing here checks that.
    std::string port;
    bool useAuthentication { false };
    std::string user;
    // Kept in logins.bin, not settings.txt. One a settings.txt from before still has is read, for
    // moving it over, and stays in settings.txt until a save that waited on logins.bin went through.
    std::string password;

    bool operator==(const ProxySettings&) const = default;
};

struct Settings {
    SearchEngine engine { SearchEngine::Unset };
    ProxySettings proxy;
    // A drag on the page moves the view with the finger, the content going against it.
    bool dragInvert { false };
    // The address the Image Share bookmark opens, as written in settings.txt with its edges trimmed.
    // Empty for none, and ImageShare.h says whether it's usable.
    std::string imageShareUrl;
    // Save User Names and Passwords, which offers to save a login after its form goes.
    bool saveLogins { true };
    // Block Ads, which filters what pages ask for through EasyList, downloaded to the SD card. Off by
    // default, as the console browser has no such thing. blockTrackers adds EasyPrivacy to it.
    bool blockAds { false };
    bool blockTrackers { false };

    bool operator==(const Settings&) const = default;
};

class SettingsStore {
public:
    // folder takes settings.txt. Nothing is read until load().
    explicit SettingsStore(std::string folder, UserFileAside::Log log = nullptr);

    // Reads the settings. False when they're missing or can't be read, which leaves the defaults.
    bool load();
    // Hands the settings to the SD card writer, which moves an unread file aside before writing.
    // With sealed, the write waits on the logins.bin save that sets it: when that one wasn't saved,
    // settings.txt isn't either and it counts as a failure, so the two files stay a pair, and the
    // saves after it keep the proxy settings settings.txt has until one with sealed goes through.
    // Once one was, the proxy password an older settings.txt had is left out from then on.
    bool save(std::shared_ptr<const std::atomic<bool>> sealed = nullptr) const;
    // True once after a save the writer couldn't make. Safe from any thread.
    bool takeSaveFailure() { return m_saveFailed->exchange(false); }
    // Back to the defaults, in memory only until save().
    void reset();
    // Whether the loaded settings.txt had a proxy password, which only an older one has.
    bool hasOldPassword() const { return !m_oldPassword.empty(); }
    // Leaves that password out of the saves from now on.
    void forgetOldPassword();

    const Settings& values() const { return m_values; }
    Settings& values() { return m_values; }

private:
    std::string path() const;

    std::string m_folder;
    UserFileAside m_file;
    Settings m_values;
    std::shared_ptr<std::atomic<bool>> m_saveFailed { std::make_shared<std::atomic<bool>>(false) };
    // The proxy password the loaded settings.txt had, written back with every save until m_moved.
    std::string m_oldPassword;
    // Set by the writer once logins.bin was saved with the proxy's password.
    std::shared_ptr<std::atomic<bool>> m_moved { std::make_shared<std::atomic<bool>>(false) };
    // The proxy lines settings.txt has on the card, and whether a save with sealed that wasn't saved
    // holds them there. Only the writer touches it once load() or reset() has made it.
    struct CardProxy {
        std::string lines;
        bool held { false };
    };
    std::shared_ptr<CardProxy> m_card { std::make_shared<CardProxy>() };
};

// The Set User Agent choices, in the picker's order. Choice 0, "Default (WebKit)", is no override:
// pages get the engine's own agent. Choice 1, "Wii U", is the console browser's.
constexpr int kUserAgentCount = 13;
constexpr int kDefaultUserAgent = 0;
constexpr int kWiiUUserAgent = 1;

std::string userAgentName(int choice);
// The agent sent for a choice, with <lang> as the console's language code, <country> as its country
// code, which the Android agent lowercases, and <region> as JP, US or EU. Empty for the default and
// for one out of range.
std::string userAgent(int choice, const std::string& lang, const std::string& country, const std::string& region);
// What a tab sends for a choice: userAgent's string, or engineAgent for the default, which is no
// override. An empty string would go out as no User-Agent header, and yahoo.com and reddit.com
// refuse that.
std::string agentToSend(int choice, const std::string& lang, const std::string& country, const std::string& region,
    const std::string& engineAgent);
// The console browser's own agent, with <region> as JP, US or EU. It's what the Wii U choice sends,
// and what Biscotti Web starts on when BISCOTTI_WEB_STOCK_UA is on.
std::string stockUserAgent(const std::string& region);

// The Accept-Language tags for the console's language and region, the most wanted first: "en-US"
// and "en" for a US console in English. A European console has no one country, so it gets the
// language alone.
std::vector<std::string> acceptLanguages(const std::string& lang, const std::string& region);

} // namespace BiscottiWeb
