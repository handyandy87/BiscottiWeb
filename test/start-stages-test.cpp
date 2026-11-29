// Mac checks of StartStages.h: the load screen is drawn before the first stage that takes long, a
// start in the old order is caught, and each stage's line says how long the one before took.
#include "../src/StartStages.h"

#include <cstdio>
#include <cstring>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

static StartStages run(const std::vector<StartStage>& stages, const std::vector<StartStage>& expected, std::vector<std::string>* lines = nullptr)
{
    StartStages model(expected);
    double now = 1000;
    for (auto stage : stages) {
        auto line = model.enter(stage, now);
        if (lines)
            lines->push_back(line);
        now += 250;
    }
    return model;
}

int main()
{
    auto after = StartStages::order(true);
    auto before = StartStages::order(false);
    CHECK(after.size() == before.size());
    CHECK(after.front() == StartStage::Engine);
    CHECK(before.front() == StartStage::Engine);
    // The engine is first either way, since the shell draws with the fonts its start sets up.
    CHECK(!startStageSlow(StartStage::Engine));

    {
        auto model = run(after, after);
        CHECK(model.inOrder());
        CHECK(model.screenFirst());
    }
    {
        // The old order, with the screen after bookmarks, history, settings and the ad block.
        auto model = run(before, before);
        CHECK(model.inOrder());
        CHECK(!model.screenFirst());
    }
    {
        // Any slow stage ahead of the screen is caught, whichever one it is.
        for (auto slow : { StartStage::Bookmarks, StartStage::History, StartStage::Settings, StartStage::AdBlock, StartStage::Mii, StartStage::Tabs }) {
            CHECK(startStageSlow(slow));
            auto model = run({ StartStage::Engine, StartStage::Look, slow, StartStage::Screen }, after);
            CHECK(!model.screenFirst());
            CHECK(!model.inOrder());
        }
        CHECK(!startStageSlow(StartStage::Engine));
        CHECK(!startStageSlow(StartStage::Look));
        CHECK(!startStageSlow(StartStage::Screen));
        CHECK(!startStageSlow(StartStage::Loop));
    }
    {
        // The screen drawn first and the rest out of order is in the wrong order but still screen first.
        auto model = run({ StartStage::Engine, StartStage::Look, StartStage::Screen, StartStage::Mii, StartStage::Bookmarks }, after);
        CHECK(model.screenFirst());
        CHECK(!model.inOrder());
    }
    {
        std::vector<std::string> lines;
        run({ StartStage::Engine, StartStage::Look, StartStage::Screen }, after, &lines);
        CHECK(lines.size() == 3);
        CHECK(lines[0] == "startup: engine begins");
        CHECK(lines[1] == "startup: engine took 250 ms, look begins at 250 ms");
        CHECK(lines[2] == "startup: look took 250 ms, load screen drawn begins at 500 ms");
        std::vector<std::string> wrong;
        run({ StartStage::Engine, StartStage::Mii }, after, &wrong);
        CHECK(wrong[1].find("out of its order") != std::string::npos);
    }

    if (failures) {
        std::printf("start-stages-test: %d failed\n", failures);
        return 1;
    }
    std::printf("start-stages-test: ok\n");
    return 0;
}
