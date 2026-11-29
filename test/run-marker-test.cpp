// Mac checks for RunMarker.h: the marker is written at start, seen after an unclean or caught fatal
// exit and gone after a clean one.

#include "../src/RunMarker.h"

#include <cstdio>
#include <set>
#include <string>

using namespace BiscottiWeb;

static int failures = 0;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

int main()
{
    std::set<std::string> files;
    auto exists = [&](const std::string& path) { return files.count(path) > 0; };
    auto write = [&](const std::string& path) { files.insert(path); };
    auto remove = [&](const std::string& path) { files.erase(path); };

    CHECK(!beginRun("data", exists, write));
    CHECK(files.count("data/running") == 1);
    endRun("data", true, remove);
    CHECK(files.empty());

    CHECK(!beginRun("data", exists, write));
    // No endRun: the app died.
    CHECK(beginRun("data", exists, write));
    CHECK(files.count("data/running") == 1);
    endRun("data", true, remove);
    CHECK(!beginRun("data", exists, write));
    endRun("data", true, remove);

    // A caught fatal exit keeps the marker, and the next start is unclean.
    CHECK(!beginRun("data", exists, write));
    CHECK(!endRun("data", false, remove));
    CHECK(beginRun("data", exists, write));
    CHECK(endRun("data", true, remove));
    CHECK(files.empty());

    CHECK(planRestore(false).loadCurrent && !planRestore(false).currentOnStartPage);
    CHECK(!planRestore(true).loadCurrent && planRestore(true).currentOnStartPage);

    if (failures)
        return 1;
    printf("run-marker-test: ok\n");
    return 0;
}
