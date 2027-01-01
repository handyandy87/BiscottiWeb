#include "UserData.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

using namespace BiscottiWeb;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

static bool there(const std::string& path)
{
    struct stat info;
    return !stat(path.c_str(), &info);
}

static void write(const std::string& path, const char* text)
{
    FILE* file = fopen(path.c_str(), "wb");
    fputs(text, file);
    fclose(file);
}

static std::string read(const std::string& path)
{
    std::string out;
    if (FILE* file = fopen(path.c_str(), "rb")) {
        char c;
        while (fread(&c, 1, 1, file) == 1)
            out += c;
        fclose(file);
    }
    return out;
}

// A sync that counts.
static int syncs = 0;

static int countSync(int fd)
{
    ++syncs;
    return fsync(fd);
}

int main()
{
    const char* temp = getenv("TMPDIR");
    std::string pattern = std::string(temp ? temp : "/tmp") + "/user-data-XXXXXX";
    std::string base = mkdtemp(pattern.data());
    std::string last;
    auto log = [&](const std::string& line) { last = line; };

    CHECK(userFolder("/d", 1) == "/d/user1");
    CHECK(userFolder("/d", 12) == "/d/user12");
    CHECK(userFolder("/d", 0) == "/d");
    CHECK(userFolder("/d", 13) == "/d");

    // Nothing shared: a user starts empty.
    CHECK(prepareUserFolder(base, 2, 0, log) == base + "/user2");
    CHECK(there(base + "/user2"));
    CHECK(!there(base + "/user2/bookmarks.txt"));
    CHECK(last.find("starts with nothing") != std::string::npos);

    // Shared files: the first user takes them over, the next starts empty.
    write(base + "/bookmarks.txt", "book");
    write(base + "/settings.txt", "set");
    mkdir((base + "/icons").c_str(), 0777);
    write(base + "/icons/a.icon", "icon");
    CHECK(prepareUserFolder(base, 3, 0, log) == base + "/user3");
    CHECK(read(base + "/user3/bookmarks.txt") == "book");
    CHECK(read(base + "/user3/settings.txt") == "set");
    CHECK(read(base + "/user3/icons/a.icon") == "icon");
    CHECK(!there(base + "/user3/tabs.txt"));
    CHECK(there(base + "/users-claimed"));
    CHECK(last.find("took over") != std::string::npos);
    CHECK(prepareUserFolder(base, 4, 0, log) == base + "/user4");
    CHECK(!there(base + "/user4/bookmarks.txt"));

    // A user with files keeps them.
    write(base + "/user3/bookmarks.txt", "changed");
    prepareUserFolder(base, 3, 0, log);
    CHECK(read(base + "/user3/bookmarks.txt") == "changed");
    CHECK(last.find("its own") != std::string::npos);

    // An unknown slot keeps the shared folder.
    CHECK(prepareUserFolder(base, 0, 0, log) == base);
    CHECK(last.find("isn't known") != std::string::npos);

    // A copy that can't finish leaves nothing under the real names and no marker, so the next
    // start tries again.
    std::string second = base + "/second";
    mkdir(second.c_str(), 0777);
    write(second + "/bookmarks.txt", "book");
    write(second + "/settings.txt", "set");
    mkdir((second + "/user5").c_str(), 0777);
    mkdir((second + "/user5/settings.txt.new").c_str(), 0777);
    CHECK(prepareUserFolder(second, 5, 0, log) == second + "/user5");
    CHECK(!there(second + "/user5/bookmarks.txt") && !there(second + "/user5/settings.txt"));
    CHECK(!there(second + "/user5/bookmarks.txt.new"));
    CHECK(!there(second + "/users-claimed"));
    CHECK(last.find("couldn't copy") != std::string::npos);
    rmdir((second + "/user5/settings.txt.new").c_str());
    prepareUserFolder(second, 5, 0, log);
    CHECK(read(second + "/user5/settings.txt") == "set" && there(second + "/users-claimed"));

    // An icon a failed copy left goes too, so the next start's copy isn't refused its name.
    std::string icons = base + "/icons-retry";
    mkdir(icons.c_str(), 0777);
    write(icons + "/bookmarks.txt", "book");
    mkdir((icons + "/icons").c_str(), 0777);
    write(icons + "/icons/a.icon", "a");
    write(icons + "/icons/b.icon", "b");
    mkdir((icons + "/user8").c_str(), 0777);
    mkdir((icons + "/user8/icons").c_str(), 0777);
    mkdir((icons + "/user8/icons/b.icon.new").c_str(), 0777);
    prepareUserFolder(icons, 8, 0, log);
    CHECK(last.find("couldn't copy") != std::string::npos);
    CHECK(!there(icons + "/user8/icons/a.icon") && !there(icons + "/users-claimed"));
    rmdir((icons + "/user8/icons/b.icon.new").c_str());
    prepareUserFolder(icons, 8, 0, log);
    CHECK(last.find("took over") != std::string::npos);
    CHECK(read(icons + "/user8/icons/a.icon") == "a" && read(icons + "/user8/icons/b.icon") == "b");
    // And one a take-over cut short left.
    unlink((icons + "/users-claimed").c_str());
    mkdir((icons + "/user9").c_str(), 0777);
    mkdir((icons + "/user9/icons").c_str(), 0777);
    write(icons + "/user9/taking-over", "");
    write(icons + "/user9/icons/a.icon", "");
    prepareUserFolder(icons, 9, 0, log);
    CHECK(last.find("took over") != std::string::npos);
    CHECK(read(icons + "/user9/icons/a.icon") == "a");

    // A take-over cut short after bookmarks.txt starts again from the shared files.
    std::string third = base + "/third";
    mkdir(third.c_str(), 0777);
    write(third + "/bookmarks.txt", "book");
    write(third + "/settings.txt", "set");
    write(third + "/tabs.txt", "tabs");
    mkdir((third + "/user6").c_str(), 0777);
    write(third + "/user6/taking-over", "");
    write(third + "/user6/bookmarks.txt", "bo");
    CHECK(prepareUserFolder(third, 6, 0, log) == third + "/user6");
    CHECK(read(third + "/user6/bookmarks.txt") == "book");
    CHECK(read(third + "/user6/settings.txt") == "set");
    CHECK(read(third + "/user6/tabs.txt") == "tabs");
    CHECK(!there(third + "/user6/taking-over"));
    CHECK(read(third + "/users-claimed") == "6\n");
    CHECK(sharedFilesOwner(third) == 6);
    CHECK(sharedFilesOwner(second + "/none") == -1);
    CHECK(last.find("took over") != std::string::npos);
    // Cut after users-claimed: the copy was whole and stays.
    write(third + "/user6/taking-over", "");
    write(third + "/user6/settings.txt", "changed");
    prepareUserFolder(third, 6, 0, log);
    CHECK(read(third + "/user6/settings.txt") == "changed");
    CHECK(!there(third + "/user6/taking-over"));
    // Another slot's cut-short take-over after this one claimed the files starts empty.
    mkdir((third + "/user7").c_str(), 0777);
    write(third + "/user7/taking-over", "");
    write(third + "/user7/bookmarks.txt", "bo");
    prepareUserFolder(third, 7, 0, log);
    CHECK(!there(third + "/user7/bookmarks.txt") && !there(third + "/user7/taking-over"));
    CHECK(last.find("starts with nothing") != std::string::npos);

    // logins.bin goes to the slot that took over the shared files and nobody else, once.
    write(third + "/logins.bin", "vault");
    CHECK(!takeSharedFile(third, 7, "logins.bin", log));
    CHECK(read(third + "/logins.bin") == "vault" && !there(third + "/user7/logins.bin"));
    CHECK(last.find("leaves the shared logins.bin to slot 6") != std::string::npos);
    CHECK(!takeSharedFile(third, 0, "logins.bin", log));
    CHECK(takeSharedFile(third, 6, "logins.bin", log));
    CHECK(read(third + "/user6/logins.bin") == "vault" && !there(third + "/logins.bin"));
    CHECK(!takeSharedFile(third, 6, "logins.bin", log));
    CHECK(!takeSharedFile(third, 7, "logins.bin", log) && !there(third + "/user7/logins.bin"));
    // A user with one of their own leaves the shared one where it is.
    write(third + "/logins.bin", "other");
    CHECK(!takeSharedFile(third, 6, "logins.bin", log));
    CHECK(read(third + "/user6/logins.bin") == "vault" && read(third + "/logins.bin") == "other");
    // With nothing taken over, the first user to start takes it.
    std::string fourth = base + "/fourth";
    mkdir(fourth.c_str(), 0777);
    write(fourth + "/logins.bin", "vault");
    CHECK(takeSharedFile(fourth, 3, "logins.bin", log));
    CHECK(read(fourth + "/user3/logins.bin") == "vault");
    // and the take-over is marked, so a shared one written later stays shared.
    CHECK(read(fourth + "/users-claimed") == "3\n");
    write(fourth + "/logins.bin", "later");
    CHECK(!takeSharedFile(fourth, 4, "logins.bin", log));
    CHECK(read(fourth + "/logins.bin") == "later" && !there(fourth + "/user4/logins.bin"));

    // A take-over users-claimed can't be written for leaves nothing copied, so the next user can't
    // copy them too.
    std::string fifth = base + "/fifth";
    mkdir(fifth.c_str(), 0777);
    write(fifth + "/settings.txt", "set with an old proxy password");
    mkdir((fifth + "/user8").c_str(), 0777);
    mkdir((fifth + "/user9").c_str(), 0777);
    chmod(fifth.c_str(), 0555);
    CHECK(prepareUserFolder(fifth, 8, 0, log) == fifth + "/user8");
    CHECK(last.find("couldn't mark the shared files taken") != std::string::npos);
    CHECK(!there(fifth + "/user8/settings.txt") && !there(fifth + "/user8/taking-over"));
    prepareUserFolder(fifth, 9, 0, log);
    CHECK(!there(fifth + "/user9/settings.txt"));
    chmod(fifth.c_str(), 0755);
    CHECK(read(fifth + "/settings.txt") == "set with an old proxy password" && !there(fifth + "/users-claimed"));
    // and the next start takes them over.
    prepareUserFolder(fifth, 8, 0, log);
    CHECK(read(fifth + "/user8/settings.txt") == "set with an old proxy password" && read(fifth + "/users-claimed") == "8\n");

    // A users-claimed that can't be read for a slot is written over whole before logins.bin moves.
    std::string sixth = base + "/sixth";
    mkdir(sixth.c_str(), 0777);
    write(sixth + "/logins.bin", "vault");
    write(sixth + "/users-claimed", "");
    chmod((sixth + "/users-claimed").c_str(), 0444);
    CHECK(takeSharedFile(sixth, 3, "logins.bin", log));
    CHECK(read(sixth + "/users-claimed") == "3\n");
    // When it can't be marked, logins.bin stays shared.
    std::string seventh = base + "/seventh";
    mkdir(seventh.c_str(), 0777);
    write(seventh + "/logins.bin", "vault");
    mkdir((seventh + "/users-claimed.new").c_str(), 0777);
    CHECK(!takeSharedFile(seventh, 3, "logins.bin", log));
    CHECK(read(seventh + "/logins.bin") == "vault" && !there(seventh + "/user3/logins.bin"));
    CHECK(last.find("stays shared") != std::string::npos);

    // users-claimed with no slot in it, as a power cut before its data reached the card leaves: the
    // shared files aren't taken, and the first user to start takes them over.
    std::string eighth = base + "/eighth";
    mkdir(eighth.c_str(), 0777);
    write(eighth + "/settings.txt", "set");
    write(eighth + "/users-claimed", "");
    syncs = 0;
    prepareUserFolder(eighth, 2, 0, log, countSync);
    CHECK(read(eighth + "/user2/settings.txt") == "set");
    CHECK(read(eighth + "/users-claimed") == "2\n");
    CHECK(syncs == 1);
    // A mark that comes out empty after its rename doesn't count, and nothing stays copied.
    std::string ninth = base + "/ninth";
    mkdir(ninth.c_str(), 0777);
    write(ninth + "/settings.txt", "set");
    cardRenameEmpties = "/users-claimed";
    prepareUserFolder(ninth, 2, 0, log);
    CHECK(!there(ninth + "/user2/settings.txt"));
    CHECK(last.find("couldn't mark the shared files taken") != std::string::npos);
    write(ninth + "/logins.bin", "vault");
    CHECK(!takeSharedFile(ninth, 2, "logins.bin", log));
    CHECK(read(ninth + "/logins.bin") == "vault");
    cardRenameEmpties = "";
    // and the next start writes it over and takes them.
    prepareUserFolder(ninth, 2, 0, log);
    CHECK(read(ninth + "/user2/settings.txt") == "set" && read(ninth + "/users-claimed") == "2\n");
    syncs = 0;
    std::string tenth = base + "/tenth";
    mkdir(tenth.c_str(), 0777);
    write(tenth + "/logins.bin", "vault");
    CHECK(takeSharedFile(tenth, 4, "logins.bin", log, countSync));
    CHECK(syncs == 1);

    // The slot's folder keeps the persistent id of the account it's for. One from before the account
    // file gets it at the next start, with its data left alone.
    std::string eleventh = base + "/eleventh";
    mkdir(eleventh.c_str(), 0777);
    mkdir((eleventh + "/user3").c_str(), 0777);
    write(eleventh + "/user3/bookmarks.txt", "old user");
    write(eleventh + "/user3/logins.bin", "old vault");
    CHECK(prepareUserFolder(eleventh, 3, 0x8000000a, log, countSync) == eleventh + "/user3");
    CHECK(read(eleventh + "/user3/account") == "8000000a\n");
    CHECK(prepareUserFolder(eleventh, 3, 0x8000000a, log) == eleventh + "/user3");
    // A new account in the slot gets a folder of its own, the same one each start.
    write(eleventh + "/settings.txt", "shared");
    std::string own = eleventh + "/user3-8000000b";
    CHECK(prepareUserFolder(eleventh, 3, 0x8000000b, log) == own);
    CHECK(last.find("another account's") != std::string::npos);
    CHECK(there(own) && !there(own + "/logins.bin") && !there(own + "/bookmarks.txt") && !there(own + "/settings.txt"));
    CHECK(prepareUserFolder(eleventh, 3, 0x8000000b, log) == own);
    // The first account's files stay as they were, and an id that isn't known gets the slot's folder.
    CHECK(read(eleventh + "/user3/bookmarks.txt") == "old user" && read(eleventh + "/user3/logins.bin") == "old vault");
    CHECK(prepareUserFolder(eleventh, 3, 0, log) == eleventh + "/user3");
    // An account file cut off empty is written again.
    write(eleventh + "/user3/account", "");
    CHECK(prepareUserFolder(eleventh, 3, 0x8000000a, log) == eleventh + "/user3");
    CHECK(read(eleventh + "/user3/account") == "8000000a\n");
    // The second account keeps its own folder when the slot's account file is gone, empty, damaged or
    // won't read, and doesn't put its id there.
    std::string mark = eleventh + "/user3/account";
    unlink(mark.c_str());
    CHECK(prepareUserFolder(eleventh, 3, 0x8000000b, log) == own && !there(mark));
    for (const char* text : { "", "8000", "8000000", "8000000a", "8000000ab\n", "0000000a0\n", "00000000\n", " 800000a\n", "nonsense\n" }) {
        write(mark, text);
        CHECK(prepareUserFolder(eleventh, 3, 0x8000000b, log) == own && read(mark) == text);
    }
    unlink(mark.c_str());
    mkdir(mark.c_str(), 0777);
    CHECK(prepareUserFolder(eleventh, 3, 0x8000000b, log) == own);
    // The first account still gets the slot's folder then, and a damaged file is left as it was.
    CHECK(prepareUserFolder(eleventh, 3, 0x8000000a, log) == eleventh + "/user3");
    rmdir(mark.c_str());
    write(mark, "8000");
    CHECK(prepareUserFolder(eleventh, 3, 0x8000000a, log) == eleventh + "/user3" && read(mark) == "8000");
    // A first start still takes the shared files over.
    std::string twelfth = base + "/twelfth";
    mkdir(twelfth.c_str(), 0777);
    write(twelfth + "/settings.txt", "set");
    CHECK(prepareUserFolder(twelfth, 2, 0x8000000c, log) == twelfth + "/user2");
    CHECK(read(twelfth + "/user2/settings.txt") == "set" && read(twelfth + "/user2/account") == "8000000c\n");

    std::string command = "rm -rf " + base;
    if (system(command.c_str()))
        ++failures;
    printf(failures ? "user-data-test: %d failed\n" : "user-data-test: all passed\n", failures);
    return failures != 0;
}
