// Mac checks for the engine's present/IdleFrames.h: which frames draw and which are let go.

#include "IdleFrames.h"

#include <cstdio>

using namespace Present;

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
    {
        IdleFrames idle;
        double now = 0;
        // The first two frames draw, then nothing until a change.
        CHECK(idle.draw(0, false, now += 16));
        CHECK(idle.draw(0, false, now += 16));
        CHECK(!idle.draw(0, false, now += 16));
        CHECK(!idle.draw(0, false, now += 16));
        CHECK(idle.takeSkipped() == 2);
        CHECK(idle.takeSkipped() == 0);
        // A change draws at once and settles for two more.
        CHECK(idle.draw(1, false, now += 16));
        CHECK(idle.draw(1, false, now += 16));
        CHECK(idle.draw(1, false, now += 16));
        CHECK(!idle.draw(1, false, now += 16));
        // Something moving draws every frame.
        for (int frame = 0; frame < 10; ++frame)
            CHECK(idle.draw(1, true, now += 16));
        CHECK(idle.draw(1, false, now += 16));
        CHECK(idle.draw(1, false, now += 16));
        CHECK(!idle.draw(1, false, now += 16));
    }
    {
        // A still screen draws once a second all the same.
        IdleFrames idle;
        double now = 0;
        int drawn = 0;
        for (int frame = 0; frame < 300; ++frame)
            drawn += idle.draw(7, false, now += 1000.0 / 60);
        CHECK(drawn >= 7 && drawn <= 9);
        CHECK(idle.takeSkipped() == static_cast<unsigned>(300 - drawn));
    }
    {
        // The count wrapping around is still a change.
        IdleFrames idle;
        double now = 0;
        for (int frame = 0; frame < 4; ++frame)
            idle.draw(0xffffffffu, false, now += 16);
        CHECK(!idle.draw(0xffffffffu, false, now += 16));
        CHECK(idle.draw(0, false, now += 16));
    }

    if (failures)
        fprintf(stderr, "idle-frames-test: %d failed\n", failures);
    else
        printf("idle-frames-test: all passed\n");
    return failures ? 1 : 0;
}
