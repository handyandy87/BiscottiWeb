// The proxy's password goes in logins.bin, sealed, and settings.txt never gets a new one.

#pragma once

#include "LoginStore.h"
#include "Settings.h"

#include <atomic>
#include <memory>

namespace BiscottiWeb {

// Puts the settings' proxy password in logins.bin and saves both files, logins.bin first.
// settings.txt is written only once logins.bin is, so when that save fails both stay as they were, a
// password an older settings.txt has included, and the next start moves it again. False when
// logins.bin can't take it: no key, a password over kMaxLoginField, or the cipher failing. Then
// logins.bin keeps what it had and settings.txt is saved alone, still with an older file's password.
inline bool saveProxyPassword(SettingsStore& settings, LoginStore& logins)
{
    const std::string& password = settings.values().proxy.password;
    if (logins.hasKey() && password.size() <= kMaxLoginField) {
        std::string& kept = logins.records().proxyPassword;
        wipe(kept);
        kept = password;
        auto written = std::make_shared<std::atomic<bool>>(false);
        if (logins.save(written)) {
            settings.save(written);
            return true;
        }
    }
    settings.save();
    return false;
}

// What a start did with the proxy's password.
enum class ProxyStart {
    // settings.txt had none, and the settings have logins.bin's.
    FromLogins,
    // settings.txt's moved into logins.bin.
    Moved,
    // settings.txt's couldn't move, no key included, and stays there.
    NotMoved,
    // logins.bin had one, written after settings.txt's, so settings.txt's is dropped.
    Dropped,
};

// At a start, with both files loaded: a password an older settings.txt has moves into logins.bin,
// unless logins.bin already has one. That one is newer, a settings.txt save that didn't go through
// left the older one behind, so settings.txt's is dropped and the settings get logins.bin's.
inline ProxyStart startProxyPassword(SettingsStore& settings, LoginStore& logins)
{
    std::string& password = settings.values().proxy.password;
    const std::string& sealed = logins.records().proxyPassword;
    if (password.empty()) {
        password = sealed;
        return ProxyStart::FromLogins;
    }
    if (!sealed.empty()) {
        wipe(password);
        password = sealed;
        settings.forgetOldPassword();
        settings.save();
        return ProxyStart::Dropped;
    }
    return logins.hasKey() && saveProxyPassword(settings, logins) ? ProxyStart::Moved : ProxyStart::NotMoved;
}

// The shared settings.txt the user took over is a copy of an older file's when it has a proxy
// password, and the user's logins.bin has that one or a newer one once sealedOnCard. Then it's
// rewritten without it. True when that was queued.
inline bool dropSharedPassword(SettingsStore& shared, bool sealedOnCard)
{
    if (!sealedOnCard || !shared.load() || !shared.hasOldPassword())
        return false;
    shared.forgetOldPassword();
    shared.save();
    return true;
}

} // namespace BiscottiWeb
