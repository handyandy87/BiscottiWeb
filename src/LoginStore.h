// The user names and passwords Biscotti Web saves for sites, the sites it never offers to save for,
// and the proxy's password, kept on the SD card in logins.bin, sealed with a key that comes from
// the console and never goes to the card. Nothing here logs or writes out an origin, a user name or
// a password; callers log counts only.
//
// logins.bin is "BSCL", a version byte of 1, a 16-byte salt, a 12-byte nonce, then the records
// sealed with AES-256-GCM and its 16-byte tag. The key is HKDF-SHA256 of the console's key material
// with the salt, so a card read on another console, or a file changed by a byte, doesn't open. The
// header is the GCM's additional data. Each save draws a new salt and nonce.

#pragma once

#include <atomic>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace BiscottiWeb {

struct SavedLogin {
    // The login form's origin, scheme://host with :port when it isn't the scheme's default.
    std::string origin;
    std::string user;
    std::string password;
    bool operator==(const SavedLogin&) const = default;
};

struct LoginRecords {
    // The most recently used first, at most kMaxSavedLogins.
    std::vector<SavedLogin> logins;
    // Origins picked Never for This Site on, at most kMaxNeverOrigins, the latest first.
    std::vector<std::string> never;
    std::string proxyPassword;
    bool empty() const { return logins.empty() && never.empty() && proxyPassword.empty(); }
    bool operator==(const LoginRecords&) const = default;
};

// The console browser's limit isn't known, so these are mine. Past them the oldest goes.
constexpr size_t kMaxSavedLogins = 256;
constexpr size_t kMaxNeverOrigins = 256;
// Longer strings than this aren't saved.
constexpr size_t kMaxLoginField = 1024;

// What a submitted login gets asked.
enum class LoginOffer {
    // Saved already as it is.
    None,
    // Nothing saved for the origin and user: "Save this user name and password?"
    Save,
    // The origin and user are saved with another password: "Update password?"
    Update,
    // The origin is on the never list.
    Never,
    // Empty origin, empty password, or a field over kMaxLoginField.
    Unsaveable,
};

// Whether a form's origin gets logins saved and filled: https with a host. Anything else, "null"
// included, doesn't.
bool loginOriginOk(const std::string& origin);
// Whether a form's origin is the page's own, the page's address taken to scheme://host:port. The
// page's certificate only speaks for its own origin, so a form in a frame from anywhere else gets
// nothing saved or filled.
bool loginOriginIsPages(const std::string& origin, const std::string& pageAddress);
// A record whose origin is a bare host name, as older files have, becomes https:// and the host, so
// it only fills over https on the default port. Where that makes two of the same origin and user, or
// the same never origin twice, the first in the list stays, and one over kMaxLoginField goes. load()
// runs it.
void upgradeHostOnly(LoginRecords&);

LoginOffer offerFor(const LoginRecords&, const std::string& origin, const std::string& user, const std::string& password);
// Saves or updates the login and moves it to the front. False when it can't be saved.
bool remember(LoginRecords&, const std::string& origin, const std::string& user, const std::string& password);
// Puts the origin on the never list and drops its saved logins.
void neverFor(LoginRecords&, const std::string& origin);
// The login to fill for an origin, the most recently used, or null.
const SavedLogin* loginFor(const LoginRecords&, const std::string& origin);
// Moves an origin's login to the front, for one just filled.
void touch(LoginRecords&, const std::string& origin);

// The records as the bytes that get sealed, and back. decode is false, with out empty, for anything
// that isn't exactly what encode writes.
std::string encodeLogins(const LoginRecords&);
bool decodeLogins(const std::string& bytes, LoginRecords& out);

constexpr size_t kLoginSaltSize = 16;
constexpr size_t kLoginNonceSize = 12;

// The file's bytes for plain, sealed with keyMaterial and the given salt and nonce. False when
// keyMaterial is empty or the cipher fails.
bool sealLogins(const std::string& plain, const std::string& keyMaterial, const uint8_t (&salt)[kLoginSaltSize],
    const uint8_t (&nonce)[kLoginNonceSize], std::string& out);
// The plain bytes back. False, with out empty, for a file that isn't one, was changed, or was
// sealed with other key material.
bool openLogins(const std::string& sealed, const std::string& keyMaterial, std::string& out);

// Overwrites a string's bytes before it goes.
void wipe(std::string&);

class LoginStore {
public:
    enum class Loaded {
        // No logins.bin, or an empty one.
        Missing,
        Opened,
        // logins.bin is there but can't be read or doesn't open, so it's from another console, damaged
        // or on a card with a read error. Nothing overwrites or removes it: the next save, Delete All
        // or reset renames it to logins-unopened-<UTC date and time>.bin first, and doesn't write
        // when that fails.
        Unopened,
        // There's no key material, so nothing is read or saved.
        NoKey,
    };

    // folder takes logins.bin. keyMaterial is the console's, empty for none.
    LoginStore(std::string folder, std::string keyMaterial);
    ~LoginStore();

    Loaded load();
    // Seals the records and saves them through a file next to it, so a cut-off write leaves the old
    // one. False, with nothing queued, when there's no key, the proxy's password is over
    // kMaxLoginField or the cipher or the random bytes fail. written, when given, is set by the
    // writer once logins.bin was saved.
    bool save(std::shared_ptr<std::atomic<bool>> written = nullptr);
    // Delete All User Names and Passwords: the logins and the never list go, the proxy's password
    // stays.
    void deleteAll();
    // Reset Save Data: the records go and logins.bin with them. An unopened logins.bin is set aside
    // instead, and the ones set aside before stay.
    void reset();
    bool hasKey() const { return !m_key.empty(); }
    // True once after the writer couldn't save, remove or set aside logins.bin. Safe from any thread.
    bool takeSaveFailure() { return m_saveFailed->exchange(false); }
    // True once after the writer set an unopened logins.bin aside.
    bool takeSetAside() { return m_setAside->exchange(false); }
    // True when the folder keeps logins that didn't open on this console, set aside or to be set
    // aside by the next save, Delete All or reset, none of which removes them.
    bool keepsUnopened() const { return m_keepsUnopened->load(); }

    const LoginRecords& records() const { return m_records; }
    LoginRecords& records() { return m_records; }

private:
    std::string path() const;
    // Queues the writer job that sets an unopened logins.bin aside, then saves sealed in its place,
    // or removes it when sealed is empty.
    void write(std::string sealed, std::shared_ptr<std::atomic<bool>> written = nullptr);

    std::string m_folder;
    std::string m_key;
    LoginRecords m_records;
    // Set while an unopened logins.bin waits to be set aside. The writer clears it once it's done.
    std::shared_ptr<std::atomic<bool>> m_unopened { std::make_shared<std::atomic<bool>>(false) };
    std::shared_ptr<std::atomic<bool>> m_setAside { std::make_shared<std::atomic<bool>>(false) };
    std::shared_ptr<std::atomic<bool>> m_keepsUnopened { std::make_shared<std::atomic<bool>>(false) };
    std::shared_ptr<std::atomic<bool>> m_saveFailed { std::make_shared<std::atomic<bool>>(false) };
};

// The name an unopened logins.bin is set aside under, from the UTC time, with -2, -3 and on when
// exists says the name is taken.
std::string setAsideName(const std::string& folder, time_t now, const std::function<bool(const std::string&)>& exists);

} // namespace BiscottiWeb
