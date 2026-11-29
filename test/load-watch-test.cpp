// Mac checks of the engine's LoadWatch.h: what a slow load's log lines name.
#include "LoadWatch.h"

#include <cstdio>
#include <string>

using namespace Biscotti;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

static bool has(const std::vector<std::string>& lines, const std::string& part)
{
    for (auto& line : lines) {
        if (line.find(part) != std::string::npos)
            return true;
    }
    return false;
}

int main()
{
    LoadWatch watch;
    watch.reset(1000);
    watch.started(1, "www.reddit.com/", 1000);
    watch.finished(1, false, 1900);
    watch.started(2, "www.gstatic.com/recaptcha/sdk.js", 1200);
    watch.started(3, "w3-reporting.reddit.com/reports", 1300);
    watch.finished(3, true, 1327);
    for (uint64_t id = 10; id < 20; ++id) {
        watch.started(id, "styles.redditmedia.com/a.css", 2000);
        watch.finished(id, false, 2000 + id);
    }
    auto open = watch.report(34700);
    CHECK(open.front() == "12 loads finished, 1 failed, 1 still running after 33700 ms");
    CHECK(has(open, "running: 33500 ms, 200 to 33700: www.gstatic.com/recaptcha/sdk.js"));
    CHECK(has(open, "longest: 900 ms, 0 to 900: www.reddit.com/"));
    CHECK(has(open, "failed: w3-reporting.reddit.com/reports"));
    watch.finished(2, false, 34600);
    auto done = watch.report(34700);
    CHECK(has(done, "longest: 33400 ms, 200 to 33600: www.gstatic.com/recaptcha/sdk.js"));
    CHECK(has(done, "last: 33400 ms"));
    CHECK(done.size() == 1 + 3 + 3);
    watch.finished(99, false, 35000);
    watch.reset(40000);
    CHECK(watch.report(40000).front() == "0 loads finished, 0 failed, 0 still running after 0 ms");
    watch.started(5, std::string(300, 'a'), 40000);
    CHECK(watch.report(40001)[1].size() < 200);
    if (failures)
        return 1;
    std::printf("load-watch-test: passed\n");
    return 0;
}
