// Mac checks for ScriptLimit.h: what BISCOTTI_WEB_SCRIPT_LIMIT turns into.

#include "../src/ScriptLimit.h"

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
    CHECK(scriptLimitSeconds(nullptr) == 60);
    CHECK(scriptLimitSeconds("") == 60);
    CHECK(scriptLimitSeconds("0") == 0);
    CHECK(scriptLimitSeconds("0.0") == 0);
    CHECK(scriptLimitSeconds("10") == 10);
    CHECK(scriptLimitSeconds("120") == 120);
    CHECK(scriptLimitSeconds("2.5") == 2.5);
    CHECK(scriptLimitSeconds("-5") == 60);
    CHECK(scriptLimitSeconds("+5") == 60);
    CHECK(scriptLimitSeconds("abc") == 60);
    CHECK(scriptLimitSeconds("30s") == 60);
    CHECK(scriptLimitSeconds("nan") == 60);
    CHECK(scriptLimitSeconds("inf") == kScriptLimitMaxSeconds);
    CHECK(scriptLimitSeconds("1e9") == kScriptLimitMaxSeconds);
    if (failures)
        fprintf(stderr, "%d checks failed\n", failures);
    else
        printf("script-limit-test: all checks pass\n");
    return failures ? 1 : 0;
}
