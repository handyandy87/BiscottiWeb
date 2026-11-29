// Mac checks of MemoryAsk.h: the question goes to the page the engine says stopped, else the front one,
// and only a real stop is logged and asked about as a stopped script.
#include "StockMessages.h"

#include "../src/MemoryAsk.h"

#include <cstdio>

using namespace BiscottiWeb;

static int failures;

static void check(bool ok, const char* what)
{
    if (!ok) {
        printf("FAIL: %s\n", what);
        ++failures;
    }
}

static bool has(const std::string& text, const char* part)
{
    return text.find(part) != std::string::npos;
}

int main()
{
    if (!loadStockMessages())
        return 0;
    check(memoryAsk({ { 1, false }, { 2, true }, { 3, false } }, 1).page == 2, "a background tab that ran the script is the one asked about");
    check(memoryAsk({ { 1, false }, { 2, false } }, 2).page == 2, "no page named asks about the front one");
    check(memoryAsk({ }, 7).page == 7, "no pages asks about the front one");
    check(memoryAsk({ { 4, true }, { 5, true } }, 5).page == 4, "the first named page wins");

    MemoryAsk stopped = memoryAsk({ { 1, false }, { 2, true } }, 1);
    MemoryAsk pressure = memoryAsk({ { 1, false }, { 2, false } }, 2);
    check(stopped.stoppedScript, "a named page is a stopped script");
    check(!pressure.stoppedScript, "no named page is pressure alone");
    check(!memoryAsk({ }, 3).stoppedScript, "no pages is pressure alone");

    check(has(memoryAskLog(stopped, false), "script was stopped"), "a stop logs the stopped script");
    check(has(memoryAskLog(stopped, true), "again"), "a second stop logs again");
    check(!has(memoryAskLog(pressure, false), "page's script was stopped"), "pressure alone never logs a stopped script");
    check(!has(memoryAskLog(pressure, true), "page's script was stopped"), "pressure alone again never logs a stopped script");
    check(has(memoryAskLog(pressure, false), "no script was stopped"), "pressure alone says no script was stopped");
    check(has(memoryAskLog(pressure, true), "asked once"), "pressure alone again says it asked once");

    check(memoryAskText(stopped, false) == stockText("Dialog_Reboot"), "a stop keeps the stock text");
    check(memoryAskText(pressure, false) == ownText("Own_Memory_Reload"), "pressure alone doesn't claim part of the page is missing");
    check(memoryAskText(stopped, true) == ownText("Own_Memory_OpenVideo"), "a watch page is offered the video");
    check(memoryAskText(pressure, true) == ownText("Own_Memory_OpenVideo"), "the video offer says Back comes back");
    check(memoryAskButtons(false) == std::vector<std::string>({ stockText("Dialog_CancelBtn"), stockText("Dialog_RebootBtn") }), "another page answers Cancel or Reload");
    check(memoryAskButtons(true) == std::vector<std::string>({ stockText("Dialog_CancelBtn"), ownText("Own_Memory_VideoOnlyBtn") }), "a watch page answers Cancel or Video Only");

    // Every line fits the stock box: the stock text's longest line is 44 characters.
    for (bool stop : { true, false }) {
        for (bool watch : { true, false }) {
            std::string text = memoryAskText(stop ? stopped : pressure, watch);
            size_t start = 0;
            while (start <= text.size()) {
                size_t end = text.find('\n', start);
                if (end == std::string::npos)
                    end = text.size();
                check(end - start <= 44, "a line of the question is no longer than the stock text's");
                start = end + 1;
            }
        }
    }

    if (failures)
        return 1;
    printf("memory-ask-test ok\n");
    return 0;
}
