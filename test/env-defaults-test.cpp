// Mac checks for EnvDefaults.h: a default goes in only where env.txt left the name unset.

#include "../src/EnvDefaults.h"

#include <cstdio>
#include <map>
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

static std::map<std::string, std::string> run(std::map<std::string, std::string> env, int& tookDefault, int& kept)
{
    tookDefault = kept = 0;
    applyEnvDefaults([&](const char* name) -> const char* {
        auto found = env.find(name);
        return found == env.end() ? nullptr : found->second.c_str();
    },
        [&](const char* name, const char* value) { env[name] = value; },
        [&](const EnvDefault&, bool set) { ++(set ? tookDefault : kept); });
    return env;
}

int main()
{
    int tookDefault, kept;

    // Nothing in env.txt: the pressure releases go on and emoji keep the missing-glyph box.
    auto env = run({ }, tookDefault, kept);
    CHECK(env["WEBKIT_MEMORY_PRESSURE"] == "1");
    CHECK(env["WEBKIT_EMOJI_BLANK"] == "0");
    CHECK(tookDefault == 2 && kept == 0);

    // env.txt turned them off, and that stays.
    env = run({ { "WEBKIT_MEMORY_PRESSURE", "0" } }, tookDefault, kept);
    CHECK(env["WEBKIT_MEMORY_PRESSURE"] == "0");
    CHECK(tookDefault == 1 && kept == 1);

    // env.txt turned emoji blanking on, and that stays.
    env = run({ { "WEBKIT_EMOJI_BLANK", "1" } }, tookDefault, kept);
    CHECK(env["WEBKIT_EMOJI_BLANK"] == "1");
    CHECK(tookDefault == 1 && kept == 1);

    // An empty value counts as unset, the way the watchdog reads it.
    env = run({ { "WEBKIT_MEMORY_PRESSURE", "" } }, tookDefault, kept);
    CHECK(env["WEBKIT_MEMORY_PRESSURE"] == "1");

    // Other names are left alone.
    env = run({ { "WEBKIT_MEMORY_SOFT_MIB", "300" } }, tookDefault, kept);
    CHECK(env["WEBKIT_MEMORY_SOFT_MIB"] == "300");
    CHECK(env["WEBKIT_MEMORY_PRESSURE"] == "1");

    if (failures)
        fprintf(stderr, "env-defaults-test: %d failed\n", failures);
    else
        printf("env-defaults-test: all passed\n");
    return failures ? 1 : 0;
}
