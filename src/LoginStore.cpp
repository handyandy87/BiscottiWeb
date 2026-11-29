// LoginStore.h's records, their bytes and their sealing.
//
// The sealed bytes are "Biscotti Web logins 1" and a newline, then records, each a type byte and
// its strings: 'L' with origin, user name and password, 'N' with an origin, 'P' with the proxy's
// password. A string is its length, 16 bits big-endian, and its bytes.

#include "LoginStore.h"

#include "CardFile.h"

#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <dirent.h>
#include <functional>
#include <memory>
#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/kdf.h>
#include <openssl/rand.h>
#include <sys/stat.h>
#include <utility>
#include <wiiucompat.h>

namespace BiscottiWeb {

namespace {

const char* const kFormat = "Biscotti Web logins 1\n";
const char kMagic[4] = { 'B', 'S', 'C', 'L' };
constexpr uint8_t kVersion = 1;
constexpr size_t kHeaderSize = sizeof(kMagic) + 1 + kLoginSaltSize + kLoginNonceSize;
constexpr size_t kTagSize = 16;
constexpr size_t kKeySize = 32;
const char* const kInfo = "Biscotti Web logins 1";
// Well past what the limits allow, so a file this big isn't one.
constexpr size_t kMaxFile = 4 * 1024 * 1024;

bool fits(const std::string& text)
{
    return text.size() <= kMaxLoginField;
}

void putString(std::string& out, const std::string& text)
{
    out += static_cast<char>(text.size() >> 8);
    out += static_cast<char>(text.size() & 0xff);
    out += text;
}

bool getString(const std::string& bytes, size_t& at, std::string& out)
{
    if (bytes.size() - at < 2)
        return false;
    size_t length = (static_cast<uint8_t>(bytes[at]) << 8) | static_cast<uint8_t>(bytes[at + 1]);
    at += 2;
    if (length > kMaxLoginField || bytes.size() - at < length)
        return false;
    out.assign(bytes, at, length);
    at += length;
    return true;
}

bool deriveKey(const std::string& keyMaterial, const uint8_t* salt, uint8_t (&key)[kKeySize])
{
    EVP_PKEY_CTX* context = EVP_PKEY_CTX_new_id(EVP_PKEY_HKDF, nullptr);
    if (!context)
        return false;
    size_t length = kKeySize;
    bool ok = EVP_PKEY_derive_init(context) > 0 && EVP_PKEY_CTX_set_hkdf_md(context, EVP_sha256()) > 0
        && EVP_PKEY_CTX_set1_hkdf_salt(context, salt, kLoginSaltSize) > 0
        && EVP_PKEY_CTX_set1_hkdf_key(context, reinterpret_cast<const unsigned char*>(keyMaterial.data()), static_cast<int>(keyMaterial.size())) > 0
        && EVP_PKEY_CTX_add1_hkdf_info(context, reinterpret_cast<const unsigned char*>(kInfo), static_cast<int>(strlen(kInfo))) > 0
        && EVP_PKEY_derive(context, key, &length) > 0 && length == kKeySize;
    EVP_PKEY_CTX_free(context);
    return ok;
}

// Whether the folder has a logins-unopened-*.bin.
bool anySetAside(const std::string& folder)
{
    bool found = false;
    if (DIR* directory = opendir(folder.c_str())) {
        while (dirent* entry = readdir(directory)) {
            std::string name = entry->d_name;
            found = found || (!name.compare(0, 16, "logins-unopened-") && name.size() > 20 && !name.compare(name.size() - 4, 4, ".bin"));
        }
        closedir(directory);
    }
    return found;
}

// Runs work on the SD card writer, after everything handed to it before.
void onWriter(std::function<void()> work)
{
    wiiu_writer_call([](void* context) {
        std::unique_ptr<std::function<void()>> job(static_cast<std::function<void()>*>(context));
        (*job)();
    }, new std::function<void()>(std::move(work)));
}

} // namespace

void wipe(std::string& text)
{
    if (!text.empty())
        OPENSSL_cleanse(text.data(), text.size());
    text.clear();
}

bool loginOriginOk(const std::string& origin)
{
    const size_t scheme = strlen("https://");
    return !origin.compare(0, scheme, "https://") && origin.size() > scheme && origin.find('/', scheme) == std::string::npos;
}

bool loginOriginIsPages(const std::string& origin, const std::string& pageAddress)
{
    size_t scheme = pageAddress.find("://");
    if (scheme == std::string::npos)
        return false;
    size_t start = scheme + 3;
    size_t end = pageAddress.find_first_of("/?#", start);
    std::string authority = pageAddress.substr(start, end == std::string::npos ? std::string::npos : end - start);
    if (size_t at = authority.rfind('@'); at != std::string::npos)
        authority.erase(0, at + 1);
    return !authority.empty() && origin == pageAddress.substr(0, start) + authority;
}

void upgradeHostOnly(LoginRecords& records)
{
    auto upgrade = [](std::string& origin) {
        if (origin.find("://") == std::string::npos)
            origin = "https://" + origin;
    };
    std::vector<SavedLogin> logins;
    for (SavedLogin& login : records.logins) {
        upgrade(login.origin);
        bool taken = std::any_of(logins.begin(), logins.end(), [&](const SavedLogin& kept) { return kept.origin == login.origin && kept.user == login.user; });
        // One that no longer fits would make the next save one that doesn't decode.
        if (taken || !fits(login.origin))
            wipe(login.password);
        else
            logins.push_back(std::move(login));
    }
    records.logins = std::move(logins);
    std::vector<std::string> never;
    for (std::string& origin : records.never) {
        upgrade(origin);
        if (fits(origin) && std::find(never.begin(), never.end(), origin) == never.end())
            never.push_back(std::move(origin));
    }
    records.never = std::move(never);
}

LoginOffer offerFor(const LoginRecords& records, const std::string& origin, const std::string& user, const std::string& password)
{
    if (origin.empty() || password.empty() || !fits(origin) || !fits(user) || !fits(password))
        return LoginOffer::Unsaveable;
    if (std::find(records.never.begin(), records.never.end(), origin) != records.never.end())
        return LoginOffer::Never;
    for (const SavedLogin& login : records.logins) {
        if (login.origin == origin && login.user == user)
            return login.password == password ? LoginOffer::None : LoginOffer::Update;
    }
    return LoginOffer::Save;
}

bool remember(LoginRecords& records, const std::string& origin, const std::string& user, const std::string& password)
{
    if (origin.empty() || password.empty() || !fits(origin) || !fits(user) || !fits(password))
        return false;
    auto& logins = records.logins;
    for (auto it = logins.begin(); it != logins.end(); ++it) {
        if (it->origin == origin && it->user == user) {
            wipe(it->password);
            logins.erase(it);
            break;
        }
    }
    logins.insert(logins.begin(), { origin, user, password });
    while (logins.size() > kMaxSavedLogins) {
        wipe(logins.back().password);
        logins.pop_back();
    }
    // A site saved for is off the never list.
    std::erase(records.never, origin);
    return true;
}

void neverFor(LoginRecords& records, const std::string& origin)
{
    if (origin.empty() || !fits(origin))
        return;
    for (auto& login : records.logins) {
        if (login.origin == origin)
            wipe(login.password);
    }
    std::erase_if(records.logins, [&](const SavedLogin& login) { return login.origin == origin; });
    std::erase(records.never, origin);
    records.never.insert(records.never.begin(), origin);
    if (records.never.size() > kMaxNeverOrigins)
        records.never.resize(kMaxNeverOrigins);
}

const SavedLogin* loginFor(const LoginRecords& records, const std::string& origin)
{
    for (const SavedLogin& login : records.logins) {
        if (login.origin == origin)
            return &login;
    }
    return nullptr;
}

void touch(LoginRecords& records, const std::string& origin)
{
    auto& logins = records.logins;
    auto it = std::find_if(logins.begin(), logins.end(), [&](const SavedLogin& login) { return login.origin == origin; });
    if (it != logins.end() && it != logins.begin())
        std::rotate(logins.begin(), it, it + 1);
}

std::string encodeLogins(const LoginRecords& records)
{
    std::string out = kFormat;
    for (const SavedLogin& login : records.logins) {
        out += 'L';
        putString(out, login.origin);
        putString(out, login.user);
        putString(out, login.password);
    }
    for (const std::string& origin : records.never) {
        out += 'N';
        putString(out, origin);
    }
    if (!records.proxyPassword.empty()) {
        out += 'P';
        putString(out, records.proxyPassword);
    }
    return out;
}

bool decodeLogins(const std::string& bytes, LoginRecords& out)
{
    out = { };
    size_t at = strlen(kFormat);
    if (bytes.compare(0, at, kFormat))
        return false;
    LoginRecords records;
    bool ok = true;
    while (ok && at < bytes.size()) {
        char type = bytes[at++];
        if (type == 'L') {
            SavedLogin login;
            ok = getString(bytes, at, login.origin) && getString(bytes, at, login.user) && getString(bytes, at, login.password)
                && records.logins.size() < kMaxSavedLogins;
            if (ok)
                records.logins.push_back(std::move(login));
            else
                wipe(login.password);
        } else if (type == 'N') {
            std::string origin;
            ok = getString(bytes, at, origin) && records.never.size() < kMaxNeverOrigins;
            if (ok)
                records.never.push_back(std::move(origin));
        } else if (type == 'P') {
            ok = records.proxyPassword.empty() && getString(bytes, at, records.proxyPassword);
        } else {
            ok = false;
        }
    }
    if (!ok) {
        for (auto& login : records.logins)
            wipe(login.password);
        wipe(records.proxyPassword);
        return false;
    }
    out = std::move(records);
    return true;
}

bool sealLogins(const std::string& plain, const std::string& keyMaterial, const uint8_t (&salt)[kLoginSaltSize],
    const uint8_t (&nonce)[kLoginNonceSize], std::string& out)
{
    out.clear();
    if (keyMaterial.empty())
        return false;
    uint8_t key[kKeySize];
    if (!deriveKey(keyMaterial, salt, key))
        return false;
    std::string sealed(kMagic, sizeof(kMagic));
    sealed += static_cast<char>(kVersion);
    sealed.append(reinterpret_cast<const char*>(salt), kLoginSaltSize);
    sealed.append(reinterpret_cast<const char*>(nonce), kLoginNonceSize);
    sealed.resize(kHeaderSize + plain.size() + kTagSize);
    auto* bytes = reinterpret_cast<unsigned char*>(sealed.data());
    EVP_CIPHER_CTX* context = EVP_CIPHER_CTX_new();
    int length = 0;
    int final = 0;
    bool ok = context && EVP_EncryptInit_ex(context, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) > 0
        && EVP_CIPHER_CTX_ctrl(context, EVP_CTRL_GCM_SET_IVLEN, kLoginNonceSize, nullptr) > 0
        && EVP_EncryptInit_ex(context, nullptr, nullptr, key, nonce) > 0
        && EVP_EncryptUpdate(context, nullptr, &length, bytes, kHeaderSize) > 0
        && EVP_EncryptUpdate(context, bytes + kHeaderSize, &length, reinterpret_cast<const unsigned char*>(plain.data()), static_cast<int>(plain.size())) > 0
        && EVP_EncryptFinal_ex(context, bytes + kHeaderSize + length, &final) > 0
        && static_cast<size_t>(length + final) == plain.size()
        && EVP_CIPHER_CTX_ctrl(context, EVP_CTRL_GCM_GET_TAG, kTagSize, bytes + kHeaderSize + plain.size()) > 0;
    EVP_CIPHER_CTX_free(context);
    OPENSSL_cleanse(key, sizeof(key));
    if (ok)
        out = std::move(sealed);
    return ok;
}

bool openLogins(const std::string& sealed, const std::string& keyMaterial, std::string& out)
{
    out.clear();
    if (keyMaterial.empty() || sealed.size() < kHeaderSize + kTagSize || sealed.compare(0, sizeof(kMagic), kMagic, sizeof(kMagic))
        || static_cast<uint8_t>(sealed[sizeof(kMagic)]) != kVersion)
        return false;
    const auto* bytes = reinterpret_cast<const unsigned char*>(sealed.data());
    const unsigned char* salt = bytes + sizeof(kMagic) + 1;
    const unsigned char* nonce = salt + kLoginSaltSize;
    uint8_t key[kKeySize];
    if (!deriveKey(keyMaterial, salt, key))
        return false;
    size_t plainSize = sealed.size() - kHeaderSize - kTagSize;
    std::string plain(plainSize, '\0');
    unsigned char tag[kTagSize];
    memcpy(tag, bytes + kHeaderSize + plainSize, kTagSize);
    EVP_CIPHER_CTX* context = EVP_CIPHER_CTX_new();
    int length = 0;
    int final = 0;
    bool ok = context && EVP_DecryptInit_ex(context, EVP_aes_256_gcm(), nullptr, nullptr, nullptr) > 0
        && EVP_CIPHER_CTX_ctrl(context, EVP_CTRL_GCM_SET_IVLEN, kLoginNonceSize, nullptr) > 0
        && EVP_DecryptInit_ex(context, nullptr, nullptr, key, nonce) > 0
        && EVP_DecryptUpdate(context, nullptr, &length, bytes, kHeaderSize) > 0
        && EVP_DecryptUpdate(context, reinterpret_cast<unsigned char*>(plain.data()), &length, bytes + kHeaderSize, static_cast<int>(plainSize)) > 0
        && EVP_CIPHER_CTX_ctrl(context, EVP_CTRL_GCM_SET_TAG, kTagSize, tag) > 0
        && EVP_DecryptFinal_ex(context, reinterpret_cast<unsigned char*>(plain.data()) + length, &final) > 0;
    EVP_CIPHER_CTX_free(context);
    OPENSSL_cleanse(key, sizeof(key));
    if (!ok) {
        wipe(plain);
        return false;
    }
    out = std::move(plain);
    return true;
}

LoginStore::LoginStore(std::string folder, std::string keyMaterial)
    : m_folder(std::move(folder))
    , m_key(std::move(keyMaterial))
{
}

LoginStore::~LoginStore()
{
    for (auto& login : m_records.logins)
        wipe(login.password);
    wipe(m_records.proxyPassword);
    wipe(m_key);
}

std::string LoginStore::path() const
{
    return m_folder + "/logins.bin";
}

LoginStore::Loaded LoginStore::load()
{
    m_records = { };
    m_keepsUnopened->store(anySetAside(m_folder));
    // Without a key a logins.bin that's there can't be told from one that's damaged, so it's kept.
    m_unopened->store(true);
    if (m_key.empty()) {
        struct stat info;
        if (!stat(path().c_str(), &info) || errno != ENOENT)
            m_keepsUnopened->store(true);
        return Loaded::NoKey;
    }
    // A save that got cut off left logins.bin.new.
    wiiu_recover_file(path().c_str());
    std::string sealed;
    // Only a file that isn't there, or an empty one a first save left, is missing. One that's there
    // and can't be read is kept, and so is one past kMaxFile, which doesn't open.
    bool tooBig = false;
    if (!Present::readFile(path(), sealed, kMaxFile)) {
        tooBig = errno == EFBIG;
        if (!tooBig && errno != ENOENT) {
            m_keepsUnopened->store(true);
            return Loaded::Unopened;
        }
    }
    if (sealed.empty() && !tooBig) {
        m_unopened->store(false);
        return Loaded::Missing;
    }
    std::string plain;
    bool opened = !tooBig && openLogins(sealed, m_key, plain) && decodeLogins(plain, m_records);
    wipe(plain);
    upgradeHostOnly(m_records);
    m_unopened->store(!opened);
    if (!opened)
        m_keepsUnopened->store(true);
    return opened ? Loaded::Opened : Loaded::Unopened;
}

void LoginStore::write(std::string sealed, std::shared_ptr<std::atomic<bool>> written)
{
    time_t now = time(nullptr);
    onWriter([folder = m_folder, path = path(), sealed = std::move(sealed), now, unopened = m_unopened, setAside = m_setAside, kept = m_keepsUnopened,
                 failed = m_saveFailed, written = std::move(written)]() mutable {
        mkdir(folder.c_str(), 0777);
        struct stat info;
        bool there = !stat(path.c_str(), &info);
        // One that can't be looked at may be there.
        if (unopened->load() && !there && errno != ENOENT) {
            failed->store(true);
            wipe(sealed);
            return;
        }
        if (unopened->load() && there) {
            std::string aside = setAsideName(folder, now, [](const std::string& name) {
                struct stat taken;
                return !stat(name.c_str(), &taken);
            });
            if (rename(path.c_str(), aside.c_str())) {
                failed->store(true);
                wipe(sealed);
                return;
            }
            setAside->store(true);
            kept->store(true);
            there = false;
        }
        unopened->store(false);
        if (sealed.empty()) {
            if (there && remove(path.c_str()))
                failed->store(true);
            return;
        }
        if (wiiu_save_file(path.c_str(), sealed.data(), sealed.size()))
            failed->store(true);
        else if (written)
            written->store(true);
    });
}

std::string setAsideName(const std::string& folder, time_t now, const std::function<bool(const std::string&)>& exists)
{
    struct tm utc { };
    gmtime_r(&now, &utc);
    char stamp[32];
    strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &utc);
    std::string base = folder + "/logins-unopened-" + stamp;
    std::string name = base + ".bin";
    for (int count = 2; exists(name); ++count)
        name = base + "-" + std::to_string(count) + ".bin";
    return name;
}

bool LoginStore::save(std::shared_ptr<std::atomic<bool>> written)
{
    // A field over the limit would make a file that doesn't decode, and every login in it with it.
    if (m_key.empty() || !fits(m_records.proxyPassword))
        return false;
    uint8_t salt[kLoginSaltSize];
    uint8_t nonce[kLoginNonceSize];
    if (RAND_bytes(salt, sizeof(salt)) != 1 || RAND_bytes(nonce, sizeof(nonce)) != 1)
        return false;
    std::string plain = encodeLogins(m_records);
    std::string sealed;
    bool ok = sealLogins(plain, m_key, salt, nonce, sealed);
    wipe(plain);
    if (!ok)
        return false;
    write(std::move(sealed), std::move(written));
    return true;
}

void LoginStore::deleteAll()
{
    for (auto& login : m_records.logins)
        wipe(login.password);
    m_records.logins.clear();
    m_records.never.clear();
    if (m_records.proxyPassword.empty() || !save())
        write({ });
}

void LoginStore::reset()
{
    for (auto& login : m_records.logins)
        wipe(login.password);
    wipe(m_records.proxyPassword);
    m_records = { };
    write({ });
}

} // namespace BiscottiWeb
