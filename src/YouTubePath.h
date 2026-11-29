// A YouTube watch address and the lighter embed page for its video. Only http(s) on youtube.com,
// www.youtube.com, m.youtube.com (/watch?v=, /shorts/) and youtu.be with an 11 character id count;
// anything else gets no embed address. Plain C++ so the Mac can test it.

#pragma once

#include <string>

namespace BiscottiWeb {

inline bool youTubeIdChar(char c)
{
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_';
}

// An id is exactly 11 characters from the URL-safe base64 set.
inline bool youTubeId(const std::string& id)
{
    if (id.size() != 11)
        return false;
    for (char c : id) {
        if (!youTubeIdChar(c))
            return false;
    }
    return true;
}

inline std::string youTubeLower(std::string text)
{
    for (char& c : text) {
        if (c >= 'A' && c <= 'Z')
            c = static_cast<char>(c - 'A' + 'a');
    }
    return text;
}

// The video id of a watch address, or "" when it isn't one.
inline std::string youTubeWatchId(const std::string& url)
{
    std::string lower = youTubeLower(url.substr(0, 8));
    size_t hostStart;
    if (!lower.compare(0, 8, "https://"))
        hostStart = 8;
    else if (!lower.compare(0, 7, "http://"))
        hostStart = 7;
    else
        return { };
    size_t hostEnd = url.find_first_of("/?#", hostStart);
    if (hostEnd == std::string::npos)
        hostEnd = url.size();
    // A user name or a port can hide another host, so neither counts.
    std::string host = youTubeLower(url.substr(hostStart, hostEnd - hostStart));
    if (host.find_first_of("@:") != std::string::npos)
        return { };
    size_t queryAt = url.find_first_of("?#", hostEnd);
    std::string path = url.substr(hostEnd, (queryAt == std::string::npos ? url.size() : queryAt) - hostEnd);
    std::string query;
    if (queryAt != std::string::npos && url[queryAt] == '?') {
        size_t fragment = url.find('#', queryAt);
        query = url.substr(queryAt + 1, (fragment == std::string::npos ? url.size() : fragment) - queryAt - 1);
    }
    std::string id;
    if (host == "youtu.be")
        id = path.size() > 1 ? path.substr(1) : std::string();
    else if (host == "youtube.com" || host == "www.youtube.com" || host == "m.youtube.com") {
        if (path == "/watch" || path == "/watch/") {
            size_t start = 0;
            while (start <= query.size()) {
                size_t end = query.find('&', start);
                if (end == std::string::npos)
                    end = query.size();
                if (!query.compare(start, 2, "v=")) {
                    id = query.substr(start + 2, end - start - 2);
                    break;
                }
                start = end + 1;
            }
        } else if (!path.compare(0, 8, "/shorts/"))
            id = path.substr(8);
    }
    if (!id.empty() && id.back() == '/')
        id.pop_back();
    return youTubeId(id) ? id : std::string();
}

// The embed page for a watch address, with nothing else from its query, or "" when it isn't one.
inline std::string youTubeEmbedAddress(const std::string& url)
{
    std::string id = youTubeWatchId(url);
    return id.empty() ? std::string() : "https://www.youtube.com/embed/" + id;
}

} // namespace BiscottiWeb
