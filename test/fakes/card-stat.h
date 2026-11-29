// stat for Mac tests, put ahead of a source with -include: on a path ending in cardStatFails it
// fails with EIO, as a card with a read error can.

#pragma once

#include <cerrno>
#include <cstring>
#include <sys/stat.h>

inline const char* cardStatFails = "";

inline int cardStat(const char* path, struct stat* info)
{
    size_t length = strlen(path);
    size_t suffix = strlen(cardStatFails);
    if (suffix && length >= suffix && !strcmp(path + length - suffix, cardStatFails)) {
        errno = EIO;
        return -1;
    }
    return stat(path, info);
}

#define stat(path, info) cardStat(path, info)
