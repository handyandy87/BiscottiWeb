#pragma once

#include "LastGame.h"

#include <cerrno>
#include <cstring>
#include <string>

namespace BiscottiWeb {

struct BalloonTitle {
    std::string name;
    const char* outcome;
};

inline BalloonTitle takeLastGame(const char* path, uint64_t now, uint64_t self)
{
    FILE* file = std::fopen(path, "rb");
    if (!file)
        return { {}, errno == ENOENT ? "no file" : "open failed" };

    // One byte past the limit catches a longer file without reading the rest.
    char data[LastGame::kMaxFile + 1];
    size_t size = std::fread(data, 1, sizeof(data), file);
    bool failed = std::ferror(file);
    failed = std::fclose(file) != 0 || failed;
    if (std::remove(path))
        return { {}, "delete failed" };
    if (failed)
        return { {}, "read failed" };
    auto result = LastGame::parse({ data, size }, now, self);
    return { std::string(result.name), result.outcome };
}

inline BalloonTitle balloonTitle(const char* path, uint64_t now, uint64_t self, const char* enabled, const char* overrideName)
{
    // A one-off suggestion expires on this start even when env.txt supplies the name.
    BalloonTitle title = enabled && !std::strcmp(enabled, "0")
        ? BalloonTitle { {}, "disabled" } : takeLastGame(path, now, self);
    if (overrideName && *overrideName)
        title.name = overrideName;
    return title;
}

} // namespace BiscottiWeb
