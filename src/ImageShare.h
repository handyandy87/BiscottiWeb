// What the default Wii U Image Share bookmark opens. The service is gone, so the bookmark's own
// address is biscottiweb:imageshare, which the browser turns into the address in imageshare.url, or
// into a local page that says the servers are offline while there isn't one.
#pragma once

#include <cstddef>
#include <string>

namespace BiscottiWeb {

inline constexpr const char* kImageShareBookmarkURL = "biscottiweb:imageshare";
inline constexpr const char* kAboutBookmarkURL = "biscottiweb:about";
inline constexpr size_t kImageShareURLMax = 2048;

// True for an http or https address with a host, no more than kImageShareURLMax long and with no
// spaces or control characters. The reason is set when it's false.
inline bool checkImageShareURL(const std::string& text, std::string& reason)
{
    if (text.size() > kImageShareURLMax) {
        reason = "longer than " + std::to_string(kImageShareURLMax) + " characters";
        return false;
    }
    for (char character : text) {
        unsigned char byte = static_cast<unsigned char>(character);
        if (byte <= 0x20 || byte == 0x7f) {
            reason = "it has a space or a control character";
            return false;
        }
    }
    std::string lower;
    for (char character : text.substr(0, 8))
        lower += static_cast<char>(character >= 'A' && character <= 'Z' ? character + 32 : character);
    size_t hostAt = 0;
    if (!lower.compare(0, 7, "http://"))
        hostAt = 7;
    else if (!lower.compare(0, 8, "https://"))
        hostAt = 8;
    else {
        reason = "only http and https addresses work";
        return false;
    }
    if (hostAt >= text.size() || text[hostAt] == '/' || text[hostAt] == '?' || text[hostAt] == '#') {
        reason = "no host";
        return false;
    }
    return true;
}

struct ImageShareTarget {
    // The address to open, empty for the offline page.
    std::string url;
    // Why a value was turned down, empty when the setting was empty or fine.
    std::string rejected;
};

// The environment's address, when it has one, goes over settings.txt's. Either one that fails
// checkImageShareURL gives the offline page.
inline ImageShareTarget imageShareTarget(const std::string& setting, const char* environment)
{
    const std::string chosen = environment && *environment ? environment : setting;
    ImageShareTarget target;
    if (chosen.empty())
        return target;
    std::string reason;
    if (checkImageShareURL(chosen, reason))
        target.url = chosen;
    else
        target.rejected = reason;
    return target;
}

} // namespace BiscottiWeb
