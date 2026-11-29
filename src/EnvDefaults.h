// Engine switches Biscotti Web sets by itself. They're set after env.txt and before the engine
// reads them, and never over a value env.txt gave, so `NAME=0` there still turns one off.

#pragma once

#include <cstddef>

namespace BiscottiWeb {

struct EnvDefault {
    const char* name;
    const char* value;
};

// The memory watchdog's soft and hard releases, at its default lines (360 and 510 MiB of 600), and
// the missing-glyph box for emoji no font has, which a browser shows where the other apps blank it.
constexpr EnvDefault kEnvDefaults[] = {
    { "WEBKIT_MEMORY_PRESSURE", "1" },
    { "WEBKIT_EMOJI_BLANK", "0" },
};

// lookup is getenv and set is setenv's first two arguments on the console. Calls took with each
// default and whether it went in, so the log can say which ones env.txt kept.
template<typename Lookup, typename Set, typename Took>
void applyEnvDefaults(Lookup lookup, Set set, Took took)
{
    for (const EnvDefault& entry : kEnvDefaults) {
        const char* given = lookup(entry.name);
        bool unset = !given || !*given;
        if (unset)
            set(entry.name, entry.value);
        took(entry, unset);
    }
}

} // namespace BiscottiWeb
