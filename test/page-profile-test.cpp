// Mac checks for PageProfile.h: profile.txt's lines and which loads start a profile.

#include "../src/PageProfile.h"

#include <cstdio>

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
    PageProfileSettings settings;
    CHECK(settings.interval == 1000 && settings.seconds == 40 && settings.megabytes == 32);
    settings.read("interval=500\n");
    settings.read(" seconds = 30");
    settings.read("megabytes=8");
    CHECK(settings.interval == 500 && settings.seconds == 30 && settings.megabytes == 8);
    settings.read("interval=10");
    settings.read("seconds=600");
    settings.read("megabytes=0");
    CHECK(settings.interval == 100 && settings.seconds == 60 && settings.megabytes == 1);
    settings.read("# seconds=5");
    settings.read("depth=3");
    settings.read("seconds=abc");
    settings.read("");
    CHECK(settings.seconds == 60);

    // The first load starts one.
    CHECK(loadStartsProfile(false, 0, 1000));
    // A redirect or a bookmark's own load a moment later folds in.
    CHECK(!loadStartsProfile(true, 1000, 1200));
    CHECK(!loadStartsProfile(true, 1000, 5999));
    // A typed address 5 s on starts the next.
    CHECK(loadStartsProfile(true, 1000, 6000));
    CHECK(loadStartsProfile(true, 1000, 40000));

    if (failures)
        fprintf(stderr, "page-profile-test: %d failed\n", failures);
    else
        printf("page-profile-test: all passed\n");
    return failures ? 1 : 0;
}
