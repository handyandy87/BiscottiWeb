// BISCOTTI_WEB_SCRIPT_LIMIT: how many seconds of CPU time one script runs before the Tab asks whether to
// stop it. Unset or empty is kDefaultSeconds, 0 is no limit, and anything that isn't a plain
// non-negative number (a sign, a unit, trailing text) falls back to the default.

#pragma once

#include <cstdlib>

namespace BiscottiWeb {

constexpr double kScriptLimitDefaultSeconds = 60;
constexpr double kScriptLimitMaxSeconds = 86400;

inline double scriptLimitSeconds(const char* value)
{
    if (!value || !*value)
        return kScriptLimitDefaultSeconds;
    char* end = nullptr;
    double seconds = strtod(value, &end);
    if (end == value || *end || !(seconds >= 0) || value[0] == '+')
        return kScriptLimitDefaultSeconds;
    return seconds > kScriptLimitMaxSeconds ? kScriptLimitMaxSeconds : seconds;
}

} // namespace BiscottiWeb
