#include "UserData.h"

#include "CardFile.h"

#include <cerrno>
#include <charconv>
#include <cstdint>
#include <cstdio>
#include <unistd.h>
#include <dirent.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <vector>

namespace BiscottiWeb {

namespace {

bool exists(const std::string& path)
{
    struct stat info;
    return !stat(path.c_str(), &info);
}

// The copy goes to to + ".new" and takes its name only when all of it was written, so a short
// write leaves no half file under the real name.
bool copyFile(const std::string& from, const std::string& to)
{
    std::string bytes;
    if (!Present::readFile(from, bytes, SIZE_MAX))
        return false;
    std::string partial = to + ".new";
    if (!Present::writeFile(partial, bytes))
        return false;
    if (!rename(partial.c_str(), to.c_str()))
        return true;
    unlink(partial.c_str());
    return false;
}

// The slot number users-claimed holds, -1 for none.
int claimedBy(const std::string& claimed)
{
    char text[32];
    ssize_t got = Present::readFileUpTo(claimed, text, sizeof(text) - 1);
    if (got < 0)
        return -1;
    text[got] = '\0';
    int slot = -1;
    if (sscanf(text, "%d", &slot) != 1)
        slot = -1;
    return slot;
}

// Writes a small file through path.new, synced before it takes the name. One already there goes
// first: the card refuses a rename over a name that's taken.
bool writeMark(const std::string& path, const std::string& text, SyncFile sync)
{
    std::string partial = path + ".new";
    int mark = open(partial.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (mark < 0)
        return false;
    bool ok = Present::writeAll(mark, text.data(), text.size()) && sync(mark) == 0;
    ok = close(mark) == 0 && ok;
    if (ok && exists(path))
        unlink(path.c_str());
    if (!ok || rename(partial.c_str(), path.c_str())) {
        unlink(partial.c_str());
        return false;
    }
    return true;
}

// Marks slot as the one that took over the shared files and reads it back. False when the mark isn't
// there whole, so nothing counts as taken over.
bool claim(const std::string& claimed, int slot, SyncFile sync)
{
    return writeMark(claimed, std::to_string(slot) + "\n", sync) && claimedBy(claimed) == slot;
}

std::string hex(uint32_t id)
{
    char text[9];
    snprintf(text, sizeof(text), "%08x", static_cast<unsigned>(id));
    return text;
}

// Whose folder an account file says it is. Nobody's when there's no file or an empty one, Unreadable
// when it won't open or read or holds anything but eight hex digits and a newline.
enum class Owner { Nobody, Known, Unreadable };

Owner ownerOf(const std::string& path, uint32_t& id)
{
    int fd = open(path.c_str(), O_RDONLY);
    if (fd < 0)
        return errno == ENOENT ? Owner::Nobody : Owner::Unreadable;
    char text[16];
    size_t got = 0;
    ssize_t part;
    do {
        part = ::read(fd, text + got, sizeof(text) - got);
        if (part > 0)
            got += static_cast<size_t>(part);
    } while (got < sizeof(text) && (part > 0 || (part < 0 && errno == EINTR)));
    close(fd);
    if (part < 0)
        return Owner::Unreadable;
    if (!got)
        return Owner::Nobody;
    if (got != 9 || text[8] != '\n')
        return Owner::Unreadable;
    uint32_t value = 0;
    auto result = std::from_chars(text, text + 8, value, 16);
    if (result.ec != std::errc() || result.ptr != text + 8 || !value)
        return Owner::Unreadable;
    id = value;
    return Owner::Known;
}

// The names in a folder, but none that start with a dot.
std::vector<std::string> folderNames(const std::string& path)
{
    std::vector<std::string> names;
    if (DIR* directory = opendir(path.c_str())) {
        while (dirent* entry = readdir(directory)) {
            if (entry->d_name[0] != '.')
                names.push_back(entry->d_name);
        }
        closedir(directory);
    }
    return names;
}

// Removes a user folder's site icons. A take-over starts with none: the card refuses a rename over
// a name that's taken, so an icon a failed take-over left behind would fail every later copy.
void removeIcons(const std::string& folder)
{
    std::string icons = folder + "/icons";
    for (auto& name : folderNames(icons))
        unlink((icons + "/" + name).c_str());
}

} // namespace

std::string prepareUserFolder(const std::string& base, int slot, uint32_t id, const std::function<void(const std::string&)>& log, SyncFile sync)
{
    std::string folder = userFolder(base, slot);
    if (folder == base) {
        log("users: the account slot isn't known, the shared folder is used");
        return folder;
    }
    mkdir(base.c_str(), 0777);
    mkdir(folder.c_str(), 0777);
    std::string account = folder + "/account";
    if (id) {
        uint32_t ownerId = 0;
        Owner owner = ownerOf(account, ownerId);
        std::string own = folder + "-" + hex(id);
        // A folder made for this account says the slot's one is somebody else's, even when its
        // account file can't.
        if (owner == Owner::Known ? ownerId != id : exists(own)) {
            mkdir(own.c_str(), 0777);
            log("users: slot " + std::to_string(slot) + " was another account's, this one's folder is " + own);
            return own;
        }
        // One that can't be read stays as it is, since it may still name another account.
        if (owner == Owner::Unreadable)
            log("users: couldn't read " + account);
        else if (owner == Owner::Nobody && !writeMark(account, hex(id) + "\n", sync))
            log("users: couldn't write " + account);
    }
    static const char* const files[] = { "bookmarks.txt", "settings.txt", "tabs.txt" };
    bool userHas = false;
    bool sharedHas = false;
    for (const char* name : files) {
        userHas = userHas || exists(folder + "/" + name);
        sharedHas = sharedHas || exists(base + "/" + name);
    }
    std::string claimed = base + "/users-claimed";
    // Written before a take-over copies anything and removed after users-claimed, so a start after
    // a power cut in between finds it.
    std::string takingOver = folder + "/taking-over";
    if (exists(takingOver)) {
        if (claimedBy(claimed) == slot) {
            unlink(takingOver.c_str());
            log("users: slot " + std::to_string(slot) + " took over the shared files");
            return folder;
        }
        for (const char* name : files)
            unlink((folder + "/" + name).c_str());
        removeIcons(folder);
        unlink(takingOver.c_str());
        userHas = false;
        log("users: slot " + std::to_string(slot) + " has a take-over that was cut short, starting it again");
    }
    if (userHas) {
        log("users: slot " + std::to_string(slot) + " has its own bookmarks, settings and tabs");
        return folder;
    }
    // A users-claimed with no slot in it, cut off before its data reached the card, marks nothing.
    if (!sharedHas || claimedBy(claimed) != -1) {
        log("users: slot " + std::to_string(slot) + " starts with nothing of its own");
        return folder;
    }
    if (!Present::writeFile(takingOver, std::string())) {
        log("users: slot " + std::to_string(slot) + " couldn't mark a take-over, no take-over");
        return folder;
    }
    removeIcons(folder);
    int copied = 0;
    bool whole = true;
    for (const char* name : files) {
        std::string from = base + "/" + name;
        if (!exists(from))
            continue;
        if (copyFile(from, folder + "/" + name))
            ++copied;
        else
            whole = false;
    }
    // The bookmarks' site icons go along.
    std::string icons = base + "/icons";
    if (exists(icons)) {
        mkdir((folder + "/icons").c_str(), 0777);
        for (auto& name : folderNames(icons))
            whole = copyFile(icons + "/" + name, folder + "/icons/" + name) && whole;
    }
    // Without users-claimed the next user would copy them too, an older settings.txt's proxy password
    // with them.
    bool claimedNow = whole && claim(claimed, slot, sync);
    if (!claimedNow) {
        // Nothing half taken over stays, so the next start tries again from the shared files.
        for (const char* name : files)
            unlink((folder + "/" + name).c_str());
        removeIcons(folder);
        unlink(takingOver.c_str());
        log("users: slot " + std::to_string(slot) + (whole ? " couldn't mark the shared files taken" : " couldn't copy the shared files") + ", no take-over");
        return folder;
    }
    unlink(takingOver.c_str());
    log("users: slot " + std::to_string(slot) + " took over the shared files, " + std::to_string(copied) + " copied");
    return folder;
}

int sharedFilesOwner(const std::string& base)
{
    return claimedBy(base + "/users-claimed");
}

bool takeSharedFile(const std::string& base, int slot, const std::string& name, const std::function<void(const std::string&)>& log, SyncFile sync)
{
    std::string folder = userFolder(base, slot);
    std::string from = base + "/" + name;
    std::string to = folder + "/" + name;
    if (folder == base || !exists(from) || exists(to))
        return false;
    int owner = claimedBy(base + "/users-claimed");
    if (owner != -1 && owner != slot) {
        log("users: slot " + std::to_string(slot) + " leaves the shared " + name + " to slot " + std::to_string(owner));
        return false;
    }
    // Marked first, so no other user can take it while it moves.
    if (owner == -1 && !claim(base + "/users-claimed", slot, sync)) {
        log("users: slot " + std::to_string(slot) + " couldn't mark the shared " + name + " taken, it stays shared");
        return false;
    }
    mkdir(folder.c_str(), 0777);
    if (rename(from.c_str(), to.c_str())) {
        log("users: slot " + std::to_string(slot) + " couldn't move the shared " + name);
        return false;
    }
    log("users: slot " + std::to_string(slot) + " took over the shared " + name);
    return true;
}

} // namespace BiscottiWeb
