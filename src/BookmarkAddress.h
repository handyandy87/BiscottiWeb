// The address a bookmark keeps when the edit dialog's URL is typed in. A bare site name gets http://
// the way the address bar gives it, so the bookmark loads. Anything with a scheme is kept as typed.

#pragma once

#include <algorithm>
#include <cctype>
#include <string>

namespace BiscottiWeb {

// Whether a host ends in a name the way a site's does: a dot, then a last part with a letter in it.
// That leaves out bare words and numeric addresses.
inline bool looksLikeSite(const std::string& host)
{
    size_t dot = host.rfind('.');
    if (dot == std::string::npos || dot == 0 || dot + 1 == host.size())
        return false;
    return std::any_of(host.begin() + dot + 1, host.end(), [](unsigned char character) { return std::isalpha(character); });
}

// What the address field's trimmed text means: true to search for it. It's searched for when it's
// empty, has a space or a line break, names a scheme other than http and https, has a host past
// ASCII or nothing after the scheme, or, with no scheme, doesn't end like a site's name. The host
// ends at the first /, ? or #, so a query or fragment past ASCII still loads.
inline bool addressSearches(const std::string& text)
{
    auto schemed = [&](const char* scheme, size_t length) {
        return text.size() >= length && std::equal(scheme, scheme + length, text.begin(),
            [](char a, char b) { return a == std::tolower(static_cast<unsigned char>(b)); });
    };
    if (text.empty())
        return true;
    bool secure = schemed("https://", 8);
    bool plain = schemed("http://", 7);
    std::string rest = secure ? text.substr(8) : plain ? text.substr(7) : text;
    std::string host = rest.substr(0, rest.find_first_of("/?#"));
    return text.find_first_of(" \n") != std::string::npos
        || (!secure && !plain && (text.find("://") != std::string::npos || schemed("mailto:", 7)))
        || std::any_of(host.begin(), host.end(), [](unsigned char character) { return character >= 0x80; })
        || rest.find_first_not_of('/') == std::string::npos
        || (!secure && !plain && !looksLikeSite(host));
}

inline std::string bookmarkAddress(const std::string& typed)
{
    size_t first = typed.find_first_not_of(" \t\r\n");
    if (first == std::string::npos)
        return { };
    std::string text = typed.substr(first, typed.find_last_not_of(" \t\r\n") + 1 - first);
    if (text.find_first_of(" \t\r\n:") != std::string::npos)
        return text;
    return looksLikeSite(text.substr(0, text.find_first_of("/?#"))) ? "http://" + text : text;
}

} // namespace BiscottiWeb
