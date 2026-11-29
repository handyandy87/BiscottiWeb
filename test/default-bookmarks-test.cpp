// Mac checks of DefaultBookmarks.h: a first start gets the defaults, a book that exists doesn't.
#include "StockMessages.h"

#include "../src/DefaultBookmarks.h"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <utility>
#include <vector>
#include <unistd.h>
#include <wiiucompat.h>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

// While true, the writer's jobs wait here, as they do while the console's writer is busy.
static bool holdJobs;
static std::vector<std::pair<void (*)(void*), void*>> heldJobs;

extern "C" void wiiu_writer_call(void (*work)(void*), void* context)
{
    if (holdJobs)
        heldJobs.emplace_back(work, context);
    else
        work(context);
}

// While true, saves wait here, as they do while the console's writer is busy.
static bool holdSaves;
static std::vector<std::pair<std::string, std::string>> heldSaves;

extern "C" void wiiu_writer_save(const char* path, const void* data, size_t length)
{
    if (holdSaves) {
        heldSaves.push_back({ path, std::string(static_cast<const char*>(data), length) });
        return;
    }
    FILE* file = fopen(path, "wb");
    if (!file)
        return;
    fwrite(data, 1, length, file);
    fclose(file);
}

// Saves that fail from here on, as a full card's would.
static int failingSaves;

// Saves the writer made.
static int savesMade;

extern "C" int wiiu_save_file(const char* path, const void* data, size_t length)
{
    ++savesMade;
    if (failingSaves > 0) {
        --failingSaves;
        return -1;
    }
    wiiu_writer_save(path, data, length);
    return 0;
}

extern "C" void wiiu_writer_remove(const char* path)
{
    unlink(path);
}

extern "C" int wiiu_recover_file(const char*)
{
    return 0;
}

int main()
{
    if (!loadStockMessages())
        return 0;
    char pattern[] = "/tmp/biscottiweb-defaults-XXXXXX";
    std::string folder = mkdtemp(pattern);

    // No bookmarks.txt: the five come in, in order, and survive a save and a load.
    Bookmarks fresh(folder);
    bool loaded = fresh.load();
    CHECK(!loaded);
    CHECK(seedFirstStart(fresh, loaded) == 5);
    CHECK(fresh.count() == 5);
    CHECK(fresh.at(0) && fresh.at(0)->title == stockText("DefaultBookmark_Title_Google") && fresh.at(0)->url == "https://www.google.com/");
    CHECK(fresh.at(1) && fresh.at(1)->title == stockText("DefaultBookmark_Title_Nintendo"));
    CHECK(fresh.at(2) && fresh.at(2)->title == stockText("DefaultBookmark_Title_Yahoo") && fresh.at(2)->url == "https://www.yahoo.com/");
    CHECK(fresh.at(3) && fresh.at(3)->title == stockText("DefaultBookmark_Title_ImageShare") && fresh.at(3)->url == "biscottiweb:imageshare");
    CHECK(fresh.at(4) && fresh.at(4)->title == stockText("DefaultBookmark_Title_BrowserInfo") && fresh.at(4)->url == "biscottiweb:about");
    CHECK(fresh.save());
    Bookmarks again(folder);
    CHECK(again.load() && again.count() == 5);
    // The second start finds the file and adds nothing.
    CHECK(seedFirstStart(again, true) == 0 && again.count() == 5);

    // A book the user emptied is still theirs.
    for (int slot = 0; slot < kBookmarkSlots; ++slot) {
        if (again.at(slot))
            again.remove(slot);
    }
    CHECK(again.save());
    Bookmarks emptied(folder);
    bool read = emptied.load();
    CHECK(read && seedFirstStart(emptied, read) == 0 && emptied.count() == 0);
    // Reset restores them, since the book is empty.
    CHECK(seedDefaultBookmarks(emptied) == 5);
    // A book with a bookmark in it is left alone.
    Bookmarks kept(folder + "/other");
    kept.add({ "Mine", "https://mine.test/", 0, 0 });
    CHECK(seedDefaultBookmarks(kept) == 0 && kept.count() == 1);

    // Plain https addresses, except the two the browser answers itself, and no dead service's address.
    for (const auto& bookmark : defaultBookmarks()) {
        bool own = bookmark.url == kImageShareBookmarkURL || bookmark.url == kAboutBookmarkURL;
        CHECK(own || (bookmark.url.rfind("https://", 0) == 0 && bookmark.url.find('?') == std::string::npos));
        CHECK(bookmark.url.find("nintendo.net") == std::string::npos && bookmark.url.find("miiverse") == std::string::npos);
    }

    // A new icon is there for the start page at once, while the writer still holds its file, and
    // matches what's read back once it's written.
    {
        Bookmarks icons(folder + "/icons-test");
        icons.add({ "Icon", "https://icon.test/", 0, 0 });
        std::vector<uint32_t> pixels(128 * 70);
        for (size_t at = 0; at < pixels.size(); ++at)
            pixels[at] = 0xff000000u | static_cast<uint32_t>(at);
        holdSaves = true;
        BookmarkIcon kept;
        CHECK(icons.setIcon("https://icon.test/", pixels.data(), 128, 70, &kept));
        CHECK(kept.width == 64 && kept.height == 35 && kept.pixels.size() == 64u * 35u);
        CHECK(kept.pixels[1] == pixels[2] && kept.pixels[64] == pixels[2 * 128]);
        BookmarkIcon read;
        CHECK(!icons.icon("https://icon.test/", read));
        holdSaves = false;
        for (auto& [path, data] : heldSaves)
            wiiu_writer_save(path.c_str(), data.data(), data.size());
        heldSaves.clear();
        CHECK(icons.icon("https://icon.test/", read));
        CHECK(read.width == kept.width && read.height == kept.height && read.pixels == kept.pixels);
        CHECK(!icons.setIcon("https://none.test/", pixels.data(), 128, 70, &kept));
    }

    // A save the card won't take, twice, is told once. One that takes the second time isn't.
    {
        Bookmarks book(folder + "/failing");
        book.add({ "Mine", "https://mine.test/", 0, 0 });
        failingSaves = 1;
        CHECK(book.save());
        CHECK(!book.takeSaveFailure());
        failingSaves = 2;
        CHECK(book.save());
        CHECK(book.takeSaveFailure());
        CHECK(!book.takeSaveFailure());
        Bookmarks back(folder + "/failing");
        CHECK(back.load() && back.count() == 1);
    }

    // Saves queued behind each other write the last one only.
    {
        Bookmarks book(folder + "/queued");
        holdJobs = true;
        book.add({ "One", "https://one.test/", 0, 0 });
        CHECK(book.save());
        book.add({ "Two", "https://two.test/", 0, 0 });
        CHECK(book.save());
        holdJobs = false;
        int before = savesMade;
        for (auto& [work, context] : heldJobs)
            work(context);
        heldJobs.clear();
        CHECK(savesMade == before + 1);
        Bookmarks back(folder + "/queued");
        CHECK(back.load() && back.count() == 2);
    }

    std::string cleanup = "rm -rf " + folder;
    if (system(cleanup.c_str()))
        ++failures;
    if (failures) {
        std::printf("default-bookmarks-test: %d failed\n", failures);
        return 1;
    }
    std::printf("default-bookmarks-test: ok\n");
    return 0;
}
