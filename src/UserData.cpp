#include "UserData.h"

#include "CardFile.h"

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

// Marks slot as the one that took over the shared files, through users-claimed.new, synced before
// it takes the name, and reads it back. A users-claimed already there holds no slot, so it goes
// first: the card refuses a rename over a name that's taken. False when the mark isn't there whole,
// so nothing counts as taken over.
bool claim(const std::string& claimed, int slot, SyncFile sync)
{
    std::string partial = claimed + ".new";
    int mark = open(partial.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0666);
    if (mark < 0)
        return false;
    std::string text = std::to_string(slot) + "\n";
    bool ok = Present::writeAll(mark, text.data(), text.size()) && sync(mark) == 0;
    ok = close(mark) == 0 && ok;
    if (ok && exists(claimed))
        unlink(claimed.c_str());
    if (!ok || rename(partial.c_str(), claimed.c_str())) {
        unlink(partial.c_str());
        return false;
    }
    return claimedBy(claimed) == slot;
}

} // namespace

std::string prepareUserFolder(const std::string& base, int slot, const std::function<void(const std::string&)>& log, SyncFile sync)
{
    std::string folder = userFolder(base, slot);
    if (folder == base) {
        log("users: the account slot isn't known, the shared folder is used");
        return folder;
    }
    mkdir(base.c_str(), 0777);
    mkdir(folder.c_str(), 0777);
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
    if (DIR* directory = opendir(icons.c_str())) {
        mkdir((folder + "/icons").c_str(), 0777);
        std::vector<std::string> names;
        while (dirent* entry = readdir(directory)) {
            if (entry->d_name[0] != '.')
                names.push_back(entry->d_name);
        }
        closedir(directory);
        for (auto& name : names)
            whole = copyFile(icons + "/" + name, folder + "/icons/" + name) && whole;
    }
    // Without users-claimed the next user would copy them too, an older settings.txt's proxy password
    // with them.
    bool claimedNow = whole && claim(claimed, slot, sync);
    if (!claimedNow) {
        // Nothing half taken over stays, so the next start tries again from the shared files.
        for (const char* name : files)
            unlink((folder + "/" + name).c_str());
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
