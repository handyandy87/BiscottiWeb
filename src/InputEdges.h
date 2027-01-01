// The small input decisions Browser.cpp makes that the Mac can check on their own: the edges of a
// Wii Remote's buttons, what a read of pad touch events leaves down, whether a URL report resets the
// zoom, and whether the saved login fills a focused field.
#pragma once

#include <cstdint>
#include <string>

namespace BiscottiWeb {

// The remotes' buttons as the GamePad's: a press is a trigger the read it comes in and a hold until
// its release, and a release is a release. A press and its release in one read still make both
// edges, with the button in neither hold.
class RemoteEdges {
public:
    void begin()
    {
        m_trigger = 0;
        m_release = 0;
    }
    void press(uint32_t buttons)
    {
        m_trigger |= buttons & ~m_held;
        m_held |= buttons;
    }
    void release(uint32_t buttons)
    {
        m_release |= buttons & m_held;
        m_held &= ~buttons;
    }
    uint32_t held() const { return m_held; }
    uint32_t trigger() const { return m_trigger; }
    uint32_t release() const { return m_release; }

private:
    uint32_t m_held { 0 };
    uint32_t m_trigger { 0 };
    uint32_t m_release { 0 };
};

// Which screen a touch began on. A touch belongs to that screen alone: once another one is up, the
// touch is lost, for good, until the next one begins, so a dialog that closes under a finger doesn't
// hand the old touch's moves and lift back to the screen it began on.
template<class Mode>
class TouchOwner {
public:
    void begin(Mode mode)
    {
        m_mode = mode;
        m_lost = false;
    }
    Mode mode() const { return m_mode; }
    bool owns(Mode now) const { return !m_lost && now == m_mode; }
    // True once, on the first look at a touch that no longer belongs: the old screen lets go of it then.
    bool lose(Mode now)
    {
        if (m_lost || now == m_mode)
            return false;
        m_lost = true;
        return true;
    }
    // True once for a touch that went with no Ended, the GamePad gone with the finger down, when the
    // screen it began on still holds it and has to let go.
    bool drop()
    {
        if (m_lost)
            return false;
        m_lost = true;
        return true;
    }

private:
    Mode m_mode {};
    bool m_lost { false };
};

// A URL report that is a new document: the page is loading and the address differs past its
// fragment. A fragment change or a pushState on a loaded page is the same document, and keeps the
// zoom and the scroll.
inline bool newDocument(bool loading, const std::string& url, const std::string& address)
{
    return loading && url.substr(0, url.find('#')) != address.substr(0, address.find('#'));
}

// The saved login goes into a login form's fields when one of them takes focus, unless the field
// that has focus already holds text: what is there was typed, or filled a moment ago.
inline bool fillsSavedLogin(bool haveField, const std::string& value)
{
    return !haveField || value.empty();
}

// When a saved login may go into a page's login form: only for a field the user picked, so a page
// that focuses its own field gets nothing. The engine reports a form once, so one the page focused
// waits here for the user's pick.
class LoginPick {
public:
    // The engine's report of a form with focus. True when the login may go in now.
    bool reported(bool picked)
    {
        m_waiting = !picked;
        return picked;
    }
    // Whether a form the page focused waits for the user's pick.
    bool waiting() const { return m_waiting; }
    // The user picked a text field, onLogin when it's one of the reported form's. True once for a
    // form that waited.
    bool picked(bool onLogin)
    {
        if (!m_waiting || !onLogin)
            return false;
        m_waiting = false;
        return true;
    }

private:
    bool m_waiting { false };
};

// How many dialogs one page puts up with no turn of the loop between them, which is one script
// that hasn't returned. Past it they're answered unseen, so the script runs into its time limit.
constexpr int kDialogsPerScript = 10;

class DialogRun {
public:
    // Whether the page's next dialog shows, given the loop's turn count.
    bool shows(unsigned turn)
    {
        if (turn != m_turn) {
            m_turn = turn;
            m_count = 0;
        }
        return ++m_count <= kDialogsPerScript;
    }
    // Whether the dialog just refused is the first of its run, for one log line.
    bool firstRefused() const { return m_count == kDialogsPerScript + 1; }

private:
    unsigned m_turn { 0 };
    int m_count { 0 };
};

// Whether a frame runs the screens' input. A frame without a GamePad read runs on the remotes'
// buttons alone, held, triggered or released, unless a touch the GamePad left down is still held.
inline bool inputFrame(bool padRead, uint32_t remoteButtons, bool touchHeld)
{
    return padRead || (remoteButtons && !touchHeld);
}

// What the curtain leaves of a frame's presses: the GamePad's press of its button goes, and a Pro or
// Classic Controller's stays, since that player watches the TV the curtain covers and the button
// opens the address field for it.
inline uint32_t pressedPastCurtain(uint32_t pressed, uint32_t remoteTrigger, uint32_t button)
{
    return pressed & ~(button & ~remoteTrigger);
}

// The GamePad's touch as one read leaves it. A read can hold several of a finger's edges, but the
// screens see one state a frame: a touch that begins and ends inside one read shows down for the
// frame and lifts on the next, and what comes after a lift in the same read waits for the frame
// after, so the lift always shows first and a second touch isn't lost. A second touch that also
// ended in that read shows down for a frame and lifts on the one after, like the first.
class PadTouchFold {
public:
    enum class Kind { Down, Move, Up };

    // Before each read's events.
    void begin()
    {
        m_wentDown = false;
        m_stopped = false;
        if (m_liftNext) {
            m_liftNext = false;
            m_down = false;
        } else if (m_pending) {
            m_pending = false;
            m_down = true;
            m_x = m_pendingX;
            m_y = m_pendingY;
            if (m_pendingUp) {
                // Its lift is next, so a touch in this read waits behind it.
                m_pendingUp = false;
                m_liftNext = true;
                m_stopped = true;
            }
        }
        m_wasDown = m_down;
    }

    void event(Kind kind, int x, int y, double speedX = 0, double speedY = 0)
    {
        if (kind == Kind::Up) {
            if (m_stopped) {
                m_pendingUp = m_pending;
                return;
            }
            m_speedX = speedX;
            m_speedY = speedY;
            if (!m_wasDown && m_wentDown)
                m_liftNext = true;
            else
                m_down = false;
            m_stopped = true;
            return;
        }
        if (m_stopped) {
            m_pending = true;
            m_pendingUp = false;
            m_pendingX = x;
            m_pendingY = y;
            return;
        }
        m_wentDown |= kind == Kind::Down;
        m_down = true;
        m_x = x;
        m_y = y;
    }

    // The touch goes with no lift and nothing waiting, for a GamePad that went away.
    void cancel()
    {
        m_down = m_wasDown = m_wentDown = m_stopped = m_liftNext = m_pending = m_pendingUp = false;
    }

    bool down() const { return m_down; }
    int x() const { return m_x; }
    int y() const { return m_y; }
    double speedX() const { return m_speedX; }
    double speedY() const { return m_speedY; }

private:
    bool m_down { false };
    bool m_wasDown { false };
    bool m_wentDown { false };
    bool m_stopped { false };
    bool m_liftNext { false };
    bool m_pending { false };
    bool m_pendingUp { false };
    int m_x { 0 };
    int m_y { 0 };
    int m_pendingX { 0 };
    int m_pendingY { 0 };
    double m_speedX { 0 };
    double m_speedY { 0 };
};

}
