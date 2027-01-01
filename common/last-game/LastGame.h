// One record for the search balloon. Four LF-terminated lines, with time in seconds
// on the console's local clock since 2000. The browser adjusts time() for the account.
#pragma once

#include <charconv>
#include <cstdint>
#include <cstdio>
#include <string_view>

namespace LastGame {

constexpr size_t kMaxName = 255; // ACP's short name has 256 bytes including the terminator.
constexpr size_t kMaxFile = 2 + 17 + 21 + kMaxName + 1;
constexpr char kPath[] = "/vol/external01/wiiu/biscottiweb/last-game.txt";

inline bool gameId(uint64_t id)
{
    // Menu entries for homebrew use 0005000F and run under Health and Safety (00050010).
    // The installed Homebrew Launcher channel has a game ID.
    return (id >> 32) == 0x00050000 && id != 0x0005000013374842ULL;
}

inline bool validName(std::string_view name)
{
    if (name.empty() || name.size() > kMaxName)
        return false;

    bool visible = false;
    for (size_t i = 0; i < name.size();) {
        unsigned char lead = name[i++];
        uint32_t code = lead;
        if (lead >= 0x80) {
            if (lead < 0xc2 || lead > 0xf4)
                return false;
            unsigned count = lead < 0xe0 ? 1 : lead < 0xf0 ? 2 : 3;
            code &= 0x3f >> count;
            for (unsigned j = 0; j < count; ++j) {
                if (i == name.size())
                    return false;
                unsigned char next = name[i++];
                if ((next & 0xc0) != 0x80)
                    return false;
                code = (code << 6) | (next & 0x3f);
            }
            // Reject overlong encodings, surrogate halves and values past Unicode.
            if ((count == 2 && code < 0x800) || (count == 3 && code < 0x10000)
                || (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff)
                return false;
        }
        if (code < 0x20 || (code >= 0x7f && code <= 0x9f) || code == 0x2028 || code == 0x2029)
            return false;
        if (code != ' ' && code != 0x3000 && code != 0xa0)
            visible = true;
    }
    return visible;
}

inline size_t format(char (&out)[kMaxFile + 1], uint64_t id, uint64_t seconds, std::string_view name)
{
    if (!gameId(id) || !validName(name))
        return 0;
    int size = std::snprintf(out, sizeof(out), "1\n%016llX\n%llu\n%.*s\n",
        static_cast<unsigned long long>(id), static_cast<unsigned long long>(seconds),
        static_cast<int>(name.size()), name.data());
    return size > 0 && static_cast<size_t>(size) <= kMaxFile ? size : 0;
}

struct Result {
    std::string_view name;
    const char* outcome;
};

inline Result parse(std::string_view file, uint64_t now, uint64_t self)
{
    constexpr Result invalid { {}, "invalid file" };
    if (file.size() > kMaxFile || file.size() < 23 || !file.starts_with("1\n")
        || file[18] != '\n' || file.back() != '\n')
        return invalid;
    uint64_t id;
    const char* start = file.data();
    auto title = std::from_chars(start + 2, start + 18, id, 16);
    if (title.ec != std::errc() || title.ptr != start + 18 || !gameId(id) || id == self)
        return invalid;

    auto end = file.find('\n', 19);
    if (end > 39 || end == file.size() - 1)
        return invalid;
    uint64_t seconds;
    auto time = std::from_chars(start + 19, start + end, seconds);
    if (time.ec != std::errc() || time.ptr != start + end)
        return invalid;
    auto name = file.substr(end + 1, file.size() - end - 2);
    if (!validName(name))
        return invalid;
    if (seconds > now)
        return { {}, "future timestamp" };
    if (now - seconds >= 600)
        return { {}, "expired" };
    return { name, "last game" };
}

} // namespace LastGame
