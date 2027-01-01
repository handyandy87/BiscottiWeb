// Checks the next save after a read error with a writer that runs only when drained.
#include "Bookmarks.h"
#include "CardFile.h"
#include "History.h"
#include "Settings.h"
#include "UserFileAside.h"

#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>
#include <utility>
#include <vector>
#include <wiiucompat.h>

using namespace BiscottiWeb;
namespace fs = std::filesystem;

static int failures;
#define CHECK(condition) do { if (!(condition)) { \
    fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); ++failures; \
} } while (0)

static std::vector<std::pair<void (*)(void*), void*>> jobs;
static std::vector<std::string> lines;
static int saves;

extern "C" void wiiu_writer_call(void (*work)(void*), void* context)
{
    jobs.emplace_back(work, context);
}

static void drain()
{
    for (auto [work, context] : std::exchange(jobs, { }))
        work(context);
}

extern "C" int wiiu_save_file(const char* path, const void* bytes, size_t size)
{
    ++saves;
    return Present::writeFile(path, bytes, size) ? 0 : -1;
}

extern "C" void wiiu_writer_save(const char* path, const void* bytes, size_t size)
{
    wiiu_save_file(path, bytes, size);
}

extern "C" void wiiu_writer_remove(const char* path)
{
    unlink(path);
}

extern "C" int wiiu_recover_file(const char*)
{
    return 0;
}

static void logLine(const char* format, ...)
{
    char text[256];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    lines.emplace_back(text);
}

static std::string readText(const fs::path& path)
{
    std::string text;
    CHECK(Present::readFile(path.string(), text, SIZE_MAX));
    return text;
}

static std::vector<fs::path> setAsides(const fs::path& folder, const std::string& stem)
{
    std::vector<fs::path> found;
    for (const auto& entry : fs::directory_iterator(folder)) {
        const auto& path = entry.path();
        if (path.filename().string().starts_with(stem + "-unread-") && path.extension() == ".txt")
            found.push_back(path);
    }
    return found;
}

template<typename Store, typename Empty, typename Edit>
static void checkStore(const fs::path& root, const std::string& stem, Empty empty, Edit edit)
{
    fs::path folder = root / stem;
    fs::path path = folder / (stem + ".txt");
    fs::create_directory(folder);
    lines.clear();
    {
        Store store(folder.string(), logLine);
        CHECK(!store.load() && empty(store));
        edit(store, "first save");
        CHECK(store.save());
        drain();
        CHECK(readText(path).find("first save") != std::string::npos);
        CHECK(setAsides(folder, stem).empty());
    }

    CHECK(fs::remove(path));
    CHECK(fs::create_directory(path));
    const std::string old("old\0bytes", 9);
    CHECK(Present::writeFile((path / "data").string(), old));
    {
        Store store(folder.string(), logLine);
        CHECK(!store.load() && empty(store));
    }
    CHECK(readText(path / "data") == old);
    CHECK(setAsides(folder, stem).empty() && lines.empty());

    Store store(folder.string(), logLine);
    CHECK(!store.load() && empty(store));
    edit(store, "replacement");
    CHECK(store.save());
    CHECK(readText(path / "data") == old);
    CHECK(setAsides(folder, stem).empty());
    int before = saves;
    cardRenameFails = true;
    drain();
    cardRenameFails = false;
    CHECK(saves == before);
    CHECK(readText(path / "data") == old);
    CHECK(setAsides(folder, stem).empty());
    if constexpr (requires { store.takeSaveFailure(); }) {
        CHECK(store.takeSaveFailure());
        CHECK(!store.takeSaveFailure());
        CHECK(lines.empty());
    } else {
        CHECK(lines.size() == 1);
        CHECK(!lines.empty() && lines.back().find(stem + ".txt not written") != std::string::npos);
    }

    lines.clear();
    CHECK(store.save());
    drain();
    CHECK(readText(path).find("replacement") != std::string::npos);
    auto asides = setAsides(folder, stem);
    CHECK(asides.size() == 1);
    if (asides.size() == 1) {
        CHECK(readText(asides.front() / "data") == old);
        CHECK(lines.size() == 1 && lines.back().ends_with(asides.front().filename().string()));
    }

    edit(store, "second save");
    CHECK(store.save());
    drain();
    CHECK(readText(path).find("second save") != std::string::npos);
    CHECK(setAsides(folder, stem) == asides && lines.size() == 1);
}

static void checkPlayerFile(const fs::path& folder)
{
    fs::path path = folder / "player.txt";
    const std::string old = "old.example\tcaptions=off\tquality=720\n";
    const std::string fresh = "new.example\tcaptions=off\tquality=360\n";
    UserFileAside file("media", logLine);
    std::string text;

    CHECK(!file.read(path.string(), text, SIZE_MAX) && text.empty() && !file.unread());
    file.save(path.string(), fresh);
    drain();
    CHECK(readText(path) == fresh);
    CHECK(setAsides(folder, "player").empty());
    CHECK(Present::writeFile(path.string(), old));

    // A size cap refuses a regular file without changing its bytes.
    lines.clear();
    CHECK(!file.read(path.string(), text, old.size() - 1) && errno == EFBIG);
    CHECK(text.empty() && file.unread());
    CHECK(readText(path) == old);
    CHECK(setAsides(folder, "player").empty() && lines.empty());
    file.save(path.string(), fresh);
    drain();
    CHECK(readText(path) == fresh);
    auto asides = setAsides(folder, "player");
    CHECK(asides.size() == 1);
    if (asides.size() == 1) {
        CHECK(readText(asides.front()) == old);
        CHECK(lines.size() == 1 && lines.back().ends_with(asides.front().filename().string()));
    }
    file.save(path.string(), "");
    drain();
    CHECK(readText(path).empty() && !file.unread());
    CHECK(setAsides(folder, "player") == asides && lines.size() == 1);
}

int main()
{
    char pattern[] = "/tmp/biscottiweb-user-file-aside-XXXXXX";
    const char* folder = mkdtemp(pattern);
    if (!folder)
        return 1;
    checkStore<Bookmarks>(folder, "bookmarks", [](const auto& book) { return !book.count(); },
        [](auto& book, const auto& title) { book.add({ title, "https://example.test/" }); });
    checkStore<History>(folder, "history",
        [](const auto& history) { return history.entries().empty(); },
        [](auto& history, const auto& title) { history.add("https://example.test/", title, 1); });
    checkStore<SettingsStore>(folder, "settings",
        [](const auto& settings) { return settings.values() == Settings { }; },
        [](auto& settings, const auto& value) { settings.values().imageShareUrl = value; });
    checkPlayerFile(folder);
    fs::remove_all(folder);
    if (failures)
        return 1;
    puts("user-file-aside-test: ok");
    return 0;
}
