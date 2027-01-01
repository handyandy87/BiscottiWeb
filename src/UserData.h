// Where one Wii U user's bookmarks, settings and open tabs are kept: a folder for each account slot
// under the data folder. The first user to start with the shared files there takes them over.

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <unistd.h>

namespace BiscottiWeb {

// Slots run 1 to 12. Any other number, which is how the account service says it can't tell, keeps
// the shared folder.
inline std::string userFolder(const std::string& base, int slot)
{
    return slot >= 1 && slot <= 12 ? base + "/user" + std::to_string(slot) : base;
}

// Syncs a file to the card before it returns. On the console that's wiiu_files_fsync_here, since the
// engine thread's fsyncs otherwise go to the SD card writer and a file closed first gets none.
using SyncFile = int (*)(int fd);

// The folder this user's data goes in, made if it isn't there. If it holds none of the files and the
// shared ones are there and nobody has taken them over, the user's copies of them start as those, and
// the take-over is marked so the next user starts empty. When it can't be marked nothing stays
// copied. log says what was done. sync makes the marks last.
// The console gives a deleted user's slot to the next new one, so the folder's account file holds the
// persistent id it belongs to. Another account in the slot gets <slot folder>-<its id in hex> and
// starts with nothing, and keeps that folder even if the account file is lost or damaged. An id of
// 0, not known, gets the slot's folder and writes no account file.
std::string prepareUserFolder(const std::string& base, int slot, uint32_t id, const std::function<void(const std::string&)>& log, SyncFile sync = fsync);

// The slot that took over the shared files, -1 for none.
int sharedFilesOwner(const std::string& base);

// Moves a file only one user may have, such as logins.bin, from the shared folder into the user's,
// once, so no other user gets it: when the user's folder hasn't one of its own and the slot is the
// one that took over the shared files, or nobody has, and then it's marked as the one that has. True
// when it moved. log says what was done. sync makes the mark last.
bool takeSharedFile(const std::string& base, int slot, const std::string& name, const std::function<void(const std::string&)>& log,
    SyncFile sync = fsync);

} // namespace BiscottiWeb
