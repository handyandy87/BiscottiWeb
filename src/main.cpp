// Biscotti Web, a web browser for the Wii U. The main thread runs Biscotti::App's loop and puts a
// frame up on both screens every vsync, and Browser.cpp's thread does everything else.

#include "OwnText.h"

#include "Account.h"
#include "AppRemotes.h"
#include "Browser.h"
#include "ConsoleSettings.h"
#include "BiscottiApp.h"
#include "IdleClock.h"
#include "IdleScreen.h"
#include "Screen.h"
#include "StartNotice.h"
#include "audio/Output.h"
#include "Heartbeat.h"
#include "wiiucompat.h"

#include <coreinit/debug.h>
#include <coreinit/time.h>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <memory>
#include <string>

int main(int, char**)
{
    // Made by the start hook. Parts the engine thread reads outlive it, so the exit hook stops it
    // first and lets go of the rest in the reverse order.
    std::unique_ptr<Present::Screen> screen;
    std::unique_ptr<Present::IdleScreen> idle;
    std::unique_ptr<Present::GamePadInput> input;
    std::unique_ptr<Present::AppRemotes> remotes;
    std::unique_ptr<BiscottiWeb::Browser> browser;
    Present::Heartbeat::Pulse mainPulse;
    bool running = false;
    bool traceSync = false;
    bool videoSourceSet = false;
    // Every 5 s the log gets what the GPU took a frame on average and how much of that was the
    // shell's layer on each screen, unless the GPU left its times at 0, as Cemu does, then the
    // screen's draw counts.
    OSTime windowStart = 0;
    OSTime syncStart = 0;
    uint64_t frameTime = 0;
    uint64_t tvLayerTime = 0;
    uint64_t gamePadLayerTime = 0;
    int frames = 0;
    Biscotti::App* appLoop = nullptr;
    // When the browser's refusal went up, 0 before.
    OSTime refusedAt = 0;

    Biscotti::AppHooks hooks;
    hooks.start = [&] {
        BiscottiWeb::logLine("Biscotti Web starting");
        BiscottiWeb::readEnvironment();
        // A fault on any thread writes its registers and stack to log.txt, and a main or engine loop that
        // stops gets a record there from the heartbeat's threads.
        wiiu_crash_context_start();
        Present::Heartbeat::startStallOnly();
        // Whether the account service has a name, and how many characters, but not the name. The console's
        // settings and the name are read here once and go to the engine thread.
        BiscottiWeb::ConsoleSettings console = BiscottiWeb::readConsoleSettings();
        std::string mii = BiscottiWeb::miiName();
        int characters = 0;
        for (unsigned char byte : mii)
            characters += (byte & 0xc0) != 0x80;
        if (mii.empty())
            BiscottiWeb::logLine("Mii name: none");
        else
            BiscottiWeb::logLine("Mii name: %d characters", characters);

        // The page fills both screens. The shell's bars go over it on both as the screen's layer, and
        // its dialogs and lists over that on the GamePad as its image.
        Present::Layout tv { Present::kWholeScreen, false };
        Present::Layout gamePad { Present::kWholeScreen, true };
        screen = std::make_unique<Present::Screen>(tv, gamePad);
        if (!screen->start()) {
            BiscottiWeb::logLine("no screen: %s", screen->error());
            return false;
        }
        BiscottiWeb::logLine("TV %dx%d through GX2", screen->pageWidth(), screen->pageHeight());
        const char* idleFrames = getenv("BISCOTTI_WEB_IDLE_FRAMES");
        bool idleOn = !idleFrames || strcmp(idleFrames, "0");
        screen->setIdleFrames(idleOn);
        BiscottiWeb::logLine("screen: %s", idleOn ? "a frame with nothing new isn't drawn and the screens keep the last one, BISCOTTI_WEB_IDLE_FRAMES=0 draws every frame"
                                               : "every frame drawn, BISCOTTI_WEB_IDLE_FRAMES=0");
        // Once a second while a video is up, the frames where the picture or the controls were off
        // the page by more than a pixel.
        const char* videoSync = getenv("BISCOTTI_WEB_VIDEO_SYNC");
        traceSync = videoSync && !strcmp(videoSync, "1");
        screen->traceSync(traceSync);
        BiscottiWeb::logLine(traceSync ? "video sync: a line a second while a video is up, BISCOTTI_WEB_VIDEO_SYNC=1"
                                    : "video sync: off, BISCOTTI_WEB_VIDEO_SYNC=1 for a line a second while a video is up");

        // The screensaver: the date and time on black, after 30 minutes. Off unless IDLE=1, since the
        // stock browser has none. It follows the console's clock zone, which carries daylight saving,
        // and the pack's date and time formats. It outlives the engine thread, which hands it to
        // the remotes.
        idle = std::make_unique<Present::IdleScreen>(*screen, false, [](const std::string& line) { BiscottiWeb::logLine("%s", line.c_str()); }, 1800);
        idle->showClock([] {
            auto text = BiscottiWeb::idleClockText(time(nullptr), wiiu_clock_zone_minutes(), BiscottiWeb::StartClockFormat::active());
            return Present::IdleScreen::ClockText { text.time, text.date };
        });
        // The GamePad's reader, with the keyboard left to the engine thread.
        input = std::make_unique<Present::GamePadInput>(nullptr);
        input->useSwitches();
        // The Wii Remotes and Pro Controllers, after the GamePad, which owns the sensor bar. The engine
        // thread finds them through AppRemotes::shared(), so they outlive it.
        remotes = std::make_unique<Present::AppRemotes>(*screen, BiscottiWeb::kDataDir, [](const char* line) { BiscottiWeb::logLine("%s", line); });
        remotes->start();
        browser = std::make_unique<BiscottiWeb::Browser>(*screen, *input, std::move(console), mii);
        // The reason goes on both screens for about 10 s, then the Menu. A start that worked but was forced
        // to fail (BISCOTTI_APP_FORCE_START_FAIL=1) still has its thread to stop at the exit.
        bool started = browser->start();
        if (!appLoop->checkStart(started, Present::startFailure(*screen, BiscottiWeb::ownText("Own_Start_EngineFailed")))) {
            running = started;
            return false;
        }
        // A frame a vsync, which the screen waits for.
        windowStart = OSGetSystemTime();
        syncStart = windowStart;
        mainPulse = Present::Heartbeat::watch("Main", Present::Heartbeat::mainStallMs());
        running = true;
        return true;
    };
    hooks.frame = [&] {
        mainPulse.beat();
        if (!videoSourceSet) {
            if (auto* source = browser->videoSource()) {
                screen->setVideoSource(source);
                videoSourceSet = true;
            }
        }
        // The browser takes the HOME menu's release and acquire from its own callbacks, so the
        // loop's queue of them is emptied here.
        while (appLoop->takeForeground()) { }
        // Without the console browser's layouts there's no browser: the reason stays up like a failed
        // start's, then the Menu.
        if (const std::string* refusal = browser->refusal(); refusal && !refusedAt) {
            refusedAt = OSGetSystemTime();
            BiscottiWeb::logLine("no start: %s, showing it for %u s", refusal->c_str(), Biscotti::kStartFailureHoldMs / 1000);
            Present::showNotice(*screen, BiscottiWeb::ownText("Own_Start_NeedsBrowser"), *refusal,
                BiscottiWeb::ownText("Own_Start_DownloadBrowser"));
        }
        if (refusedAt && OSTicksToMilliseconds(OSGetSystemTime() - refusedAt) >= Biscotti::kStartFailureHoldMs)
            appLoop->requestExit();
        input->poll();
        remotes->frame();
        idle->frame();
        bool drew = screen->frame();
        Media::Audio::Output::logFrames();
        if (drew) {
            auto times = screen->gpuTimes();
            frameTime += times.frame;
            tvLayerTime += times.tvLayer;
            gamePadLayerTime += times.gamePadLayer;
            ++frames;
        }
        OSTime now = OSGetSystemTime();
        if (traceSync && OSTicksToMilliseconds(now - syncStart) >= 1000) {
            syncStart = now;
            auto line = screen->takeSyncLine();
            if (!line.empty())
                BiscottiWeb::logLine("video sync: %s", line.c_str());
        }
        if (OSTicksToMilliseconds(now - windowStart) < 5000)
            return;
        if (frameTime) {
            double perFrame = 1000.0 * frames;
            BiscottiWeb::logLine("art: the GPU took %.2f ms a frame, the layer %.2f of it on the TV and %.2f on the GamePad",
                frameTime / perFrame, tvLayerTime / perFrame, gamePadLayerTime / perFrame);
        }
        auto counts = screen->takeCountLines();
        BiscottiWeb::logLine("screen: %s", counts.counts.c_str());
        if (!counts.warning.empty())
            BiscottiWeb::logLine("screen: %s", counts.warning.c_str());
        windowStart = now;
        frameTime = tvLayerTime = gamePadLayerTime = 0;
        frames = 0;
    };
    hooks.exit = [&] {
        bool stopped = true;
        if (running) {
            // The screen lets go of the players' pictures before the engine thread ends the players.
            screen->setVideoSource(nullptr);
            Present::Heartbeat::remove();
            stopped = browser->stop();
        }
        Present::Heartbeat::stop();
        if (!stopped) {
            // The engine thread may still use these, so they stay for the rest of the process.
            (void)browser.release();
            (void)remotes.release();
            (void)input.release();
            (void)idle.release();
            (void)screen.release();
            BiscottiWeb::logLine("Biscotti Web closed with the engine thread still running");
            return;
        }
        browser.reset();
        remotes.reset();
        input.reset();
        idle.reset();
        screen.reset();
        BiscottiWeb::logLine("Biscotti Web closed");
    };

    Biscotti::App app("biscottiweb", hooks, BiscottiWeb::kDataDir);
    appLoop = &app;
    return app.run();
}
