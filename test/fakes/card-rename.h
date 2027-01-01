// The SD card's rename for Mac tests, put ahead of a source with -include: it refuses a name that's
// taken, where the Mac's replaces it. A rename to a path ending in cardRenameEmpties leaves the file
// empty, as a power cut before its data reached the card does.

#pragma once

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <sys/stat.h>
#include <unistd.h>

inline const char* cardRenameEmpties = "";
inline bool cardRenameFails = false;

inline int cardRename(const char* from, const char* to)
{
    if (cardRenameFails) {
        errno = EIO;
        return -1;
    }
    struct stat info;
    if (!stat(to, &info)) {
        errno = EEXIST;
        return -1;
    }
    if (rename(from, to))
        return -1;
    size_t length = strlen(to);
    size_t suffix = strlen(cardRenameEmpties);
    if (suffix && length >= suffix && !strcmp(to + length - suffix, cardRenameEmpties))
        return truncate(to, 0);
    return 0;
}

#define rename cardRename
