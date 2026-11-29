// Mac checks for GestureSettings::integerFrom: a garbage or out of range switch keeps its default.

#include "GamePadGestures.h"

#include <cstdio>

using Present::GestureSettings;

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
    CHECK(GestureSettings::integerFrom(nullptr, 1, 60, 12) == 12);
    CHECK(GestureSettings::integerFrom("", 1, 60, 12) == 12);
    CHECK(GestureSettings::integerFrom("abc", 1, 60, 12) == 12);
    CHECK(GestureSettings::integerFrom("20px", 1, 60, 12) == 12);
    CHECK(GestureSettings::integerFrom("0", 1, 60, 12) == 12);
    CHECK(GestureSettings::integerFrom("-5", 1, 60, 12) == 12);
    CHECK(GestureSettings::integerFrom("61", 1, 60, 12) == 12);
    CHECK(GestureSettings::integerFrom("20", 1, 60, 12) == 20);
    CHECK(GestureSettings::integerFrom("0", 0, 2048, 300) == 0);
    CHECK(GestureSettings::integerFrom("junk", 0, 2048, 300) == 300);
    CHECK(GestureSettings::integerFrom("5000", 0, 2048, 300) == 300);
    CHECK(GestureSettings::integerFrom("0", 1, 1000, 70) == 70);
    CHECK(GestureSettings::integerFrom("junk", 1, 1000, 70) == 70);
    if (failures)
        return 1;
    printf("env-integer-test: ok\n");
    return 0;
}
