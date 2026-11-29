#include "Amiibo.h"

#include <cstdio>
#include <cstring>

using namespace BiscottiWeb;

static int failures = 0;
#define CHECK(x) do { if (!(x)) { printf("%s:%d: %s\n", __FILE__, __LINE__, #x); ++failures; } } while (0)

int main()
{
    AmiiboWatcher watcher;
    CHECK(watcher.poll(NfcState::Found).empty());
    auto step = watcher.begin();
    CHECK(step.events.size() == 1 && step.events[0] == "AmiiboInitStart");
    step = watcher.initialized(true);
    CHECK(step.calls.size() == 1 && step.calls[0] == AmiiboWatcher::Call::StartDetection);
    CHECK(step.events.size() == 2 && step.events[0] == "AmiiboInitEnd" && step.events[1] == "AmiiboTagSearchStart");
    CHECK(watcher.poll(NfcState::Searching).empty());
    step = watcher.poll(NfcState::Found);
    CHECK(step.calls.size() == 1 && step.calls[0] == AmiiboWatcher::Call::MountAndRead);
    // Asked once while the read is going.
    CHECK(watcher.poll(NfcState::Found).empty());
    step = watcher.read(true);
    CHECK(step.events.size() == 1 && step.events[0] == "AmiiboTagDetected");
    CHECK(watcher.held());
    CHECK(watcher.poll(NfcState::Mounted).empty());
    step = watcher.poll(NfcState::Removed);
    CHECK(step.events.size() == 2 && step.events[0] == "AmiiboTagLost" && step.events[1] == "AmiiboTagSearchStart");
    CHECK(step.calls.size() == 2 && step.calls[0] == AmiiboWatcher::Call::Unmount && step.calls[1] == AmiiboWatcher::Call::StartDetection);
    CHECK(!watcher.held());
    // A tag that can't be read goes back to searching quietly.
    CHECK(watcher.poll(NfcState::Found).calls.size() == 1);
    step = watcher.read(false);
    CHECK(step.events.empty() && step.calls.size() == 2);
    // Cancel while searching says so; a failed set-up never searches.
    step = watcher.cancel();
    CHECK(step.events.size() == 1 && step.events[0] == "AmiiboTagSearchCancel");
    CHECK(!watcher.up());
    AmiiboWatcher failed;
    failed.begin();
    step = failed.initialized(false);
    CHECK(step.calls.empty() && step.events.size() == 1 && step.events[0] == "AmiiboInitEnd");
    CHECK(failed.cancel().empty());

    const uint8_t character[3] = { 0x01, 0x23, 0xab };
    std::string json = amiiboInfoJson(character, 0x4, 0x0102, 0x1);
    CHECK(json == "{\"characterId\":\"0123ab\",\"seriesId\":\"04\",\"numberingId\":\"0102\",\"figureType\":\"01\"}");
    CHECK(amiiboScript("AmiiboTagLost", "").find("var d=null;") != std::string::npos);
    CHECK(amiiboScript("AmiiboTagDetected", json).find("CustomEvent('AmiiboTagDetected'") != std::string::npos);
    CHECK(foregroundScript().find("WiiUForeground") != std::string::npos);
    printf(failures ? "amiibo-test: %d failed\n" : "amiibo-test: all passed\n", failures);
    return failures != 0;
}
