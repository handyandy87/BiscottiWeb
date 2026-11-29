// Biscotti Web's engine thread: the pages in their Tabs, the shell over them and the GamePad's
// input. It runs on core 1 with JavaScriptCore's own threads, since the collector stops the threads
// it scans by keeping that core to itself, and it only reaches the main thread through the Screen.

#pragma once

#include "ConsoleSettings.h"
#include "GamePadInput.h"
#include "Screen.h"

#include <atomic>
#include <coreinit/thread.h>
#include <string>

namespace BiscottiWeb {

// The folder on the SD card with the log, what the engine keeps between runs, and the console
// browser's own files when they've been copied there.
extern const char* const kDataDir;

// A line to the log file and the system log. Callable from any thread.
void logLine(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
// The same with a W or an E in front of the line.
void logWarning(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
void logError(const char* fmt, ...) __attribute__((format(printf, 1, 2)));
// Each name=value line of env.txt in the data folder becomes an environment variable, for the
// engine's switches and Biscotti Web's own. Before the engine starts.
void readEnvironment();

class Browser {
public:
    // input is read on the main thread once a frame, and the engine thread takes its samples.
    // console and miiName are what main already read, which the thread uses and doesn't read again.
    Browser(Present::Screen&, Present::GamePadInput& input, ConsoleSettings console, std::string miiName);
    ~Browser();

    Browser(const Browser&) = delete;
    Browser& operator=(const Browser&) = delete;

    // Starts the engine thread. False when it couldn't be made.
    bool start();
    // Asks the engine thread to finish and waits for it. The screen has to let go of videoSource()
    // first.
    // Waits up to 5 s for the thread to end. false when it's still running: it's left alone, and
    // this object and everything the thread uses have to stay.
    bool stop();

    // Where the video box's pictures come from once the thread has made the element players, null
    // before and when they're off. For the main thread, which hands it to the screen.
    Present::VideoSource* videoSource() const { return m_videoSource; }
    // Why the engine thread stopped before the browser came up, for the main thread to put on the
    // screens. Null while it's running, and after a start that worked.
    const std::string* refusal() const { return m_refused.load() ? &m_refusal : nullptr; }

private:
    static int threadMain(int, const char**);

    Present::Screen& m_screen;
    Present::GamePadInput& m_input;
    OSThread m_thread;
    void* m_stack { nullptr };
    bool m_started { false };
    bool m_abandoned { false };
    ConsoleSettings m_console;
    std::string m_miiName;
    std::atomic<bool> m_quitting { false };
    std::atomic<Present::VideoSource*> m_videoSource { nullptr };
    std::string m_refusal;
    std::atomic<bool> m_refused { false };
};

} // namespace BiscottiWeb
