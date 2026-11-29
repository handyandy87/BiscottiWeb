// The console browser's button and page sounds, as Look read them, on the framework's UiSoundBank.
// Two mono voices of their own, taken once, play them in turn, so a sound never takes a voice from
// a page's video or audio, and a third sound cuts off the older of two still playing.

#pragma once

#include "Look.h"
#include "SoundTail.h"
#include "SoundTrace.h"
#include "UiSoundBank.h"
#include "UiSoundTriggers.h"

#include <cstdint>
#include <iterator>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace BiscottiWeb {

// What makes a sound, each the console browser's own event.
enum class Sound {
    TouchOn,
    TouchCancel,
    Button,
    Bookmarks,
    Tabs,
    AddTab,
    CloseTab,
    PreviousTab,
    NextTab,
    PageTurn,
    ZoomIn,
    ZoomOut,
    ZoomInLimit,
    ZoomOutLimit,
    TapZoomIn,
    TapZoomOut,
    BarButton,
    Check,
    Finish,
    Decide,
    Cancel,
    Error,
    BookmarkSet,
    BookmarkUnset,
    Quit,
    CurtainOpen,
    CurtainClose,
    Copy,
    // The knob of the video player's timeline taken.
    BarKnob,
    Waiting,
    WordSearch,
    WordSearchTab,
    DrumRoll,
    DrumHit,
    // The video player's: a button taken, the TV button's wave (muted in the archive, so the pack
    // leaves it out and it plays nothing) and X's curtain.
    PlayerTouchOn,
    SearchTouchOff,
    CurtainOpenE,
    // A finger sliding off a toolbar button, a click for each stretch scrolled, and the stops at a
    // scroll bar's ends: SCROLL_END for the Settings page and SCROLL_MSG for a dialog's text.
    ToolbarTouchCancel,
    ScrollClick,
    ScrollEnd,
    ScrollMessageEnd,
    // A refusal, a bookmark picked up in the book, and the video player going to the TV alone and
    // back. Which control plays each is read from the names, not from a run of the stock applet.
    Refused,
    BookmarkPickup,
    TvOnlyOn,
    TvOnlyOff,
    // The image viewer's zoom buttons on its bar, ToolbarIv's B_BtnPlus and B_BtnMinus.
    BarZoomIn,
    BarZoomOut,
    Count,
};

// Each event's name in the archive, in Sound's order.
inline constexpr const char* kSoundNames[] = {
    "SE_CMN_TOUCH_ON",
    "SE_CMN_TOUCH_CANCEL",
    "SE_SF_BTN_TOUCHOFF",
    "SE_SF_FAV_TOUCHOFF",
    "SE_SF_TAB_TOUCHOFF",
    "SE_SF_ADDTAB_TOUCHOFF",
    "SE_SF_DELTAB_TOUCHOFF",
    "SE_SF_PREV",
    "SE_SF_NEXT",
    "SE_SF_FAV_PAGE",
    "SE_SF_ZOOM_UP",
    "SE_SF_ZOOM_DOWN",
    "SE_SF_ZOOM_UP_LIMIT",
    "SE_SF_ZOOM_DOWN_LIMIT",
    "SE_SF_TAPZOOM_UP",
    "SE_SF_TAPZOOM_DOWN",
    "SE_BAR_BTN_TOUCH_OFF",
    "SE_BAR_BTN_CHECK_TOUCH_OFF",
    "SE_BAR_BTN_FINISH_TOUCH_OFF",
    "SE_BAR_DECIDE_TOUCH_OFF",
    "SE_BAR_CANCEL_TOUCH_OFF",
    "SE_BAR_ERROR_APPEAR",
    "SE_SF_FAV_SET",
    "SE_SF_FAV_UNSET",
    "SE_SF_CANCEL_TOUCHOFF",
    "SE_SURF_CURTAINOPEN_C",
    "SE_SURF_CURTAINCLOSE_E",
    "SE_SF_COPY_TOUCHOFF",
    "SE_BAR_SCROLLBAR_SELECT",
    "SE_BAR_WAITING",
    "SE_SF_WSEARCH_TOUCHOFF",
    "SE_SF_WSEARCH_ADDTAB",
    "SE_SF_DRUM_LP",
    "SE_SF_DRUMHIT",
    "SE_SF_TOUCH_ON",
    "SE_SF_SEARCH_TOUCHOFF",
    "SE_SURF_CURTAINOPEN_E",
    "SE_SF_TOUCHCANCEL",
    "SE_BAR_SCROLL",
    "SE_BAR_SCROLL_END",
    "SE_BAR_SCROLL_MSG",
    "SE_SURF_SELECTNG",
    "SE_SF_FAV_PICKUP",
    "SE_SF_VW_TVNOMI",
    "SE_SF_VW_TVNOMI2",
    "SE_BAR_BTN_ZOOM_IN_TOUCH_OFF",
    "SE_BAR_BTN_ZOOM_OUT_TOUCH_OFF",
};
static_assert(std::size(kSoundNames) == static_cast<size_t>(Sound::Count));

inline const char* soundName(Sound sound)
{
    return kSoundNames[static_cast<int>(sound)];
}

using Present::PressEvent;
using Present::PressSounds;
using Present::ScrollSounds;
using Present::SoundLogGate;
namespace SoundTail = Present::SoundTail;
namespace SoundTrace = Present::SoundTrace;

class UiSounds {
public:
    // Copies the sounds look has and takes the voices. False with no sounds, and why says why. With
    // tail each sound has zeros after it and fades out, and a sound goes on an idle voice first.
    bool load(const Look& look, std::string& why, bool tail = true)
    {
        std::vector<std::string> names(std::begin(kSoundNames), std::end(kSoundNames));
        m_bank.nameSounds([](int sound) { return kSoundNames[sound]; });
        // The roll repeats over its end, so it keeps it.
        return m_bank.load(names, [&](const std::string& name) { return look.sound(name); }, why, tail, 2, "the browser's sounds",
            static_cast<int>(Sound::DrumRoll));
    }
    // How long it plays once through, in milliseconds, 0 for one look didn't have.
    double milliseconds(Sound sound) const { return m_bank.milliseconds(static_cast<int>(sound)); }
    // Plays it from the start, if look had it, at rate times its own, and on the GamePad alone
    // when gamePadOnly.
    void play(Sound sound, double rate = 1, bool gamePadOnly = false) { m_bank.play(static_cast<int>(sound), rate, gamePadOnly); }
    // Plays it from the start and then repeats it from fromMs in, on a voice of its own that nothing
    // else cuts, until stopLoop. A second loop replaces the first. False when nothing played.
    bool loop(Sound sound, double fromMs, bool gamePadOnly = false) { return m_bank.loop(static_cast<int>(sound), fromMs, gamePadOnly); }
    // Stops the loop, if one is playing.
    void stopLoop() { m_bank.stopLoop(); }
    bool looping() const { return m_bank.looping(); }
    int64_t loopOffset() const { return m_bank.loopOffset(); }
    uint32_t loopRate() const { return m_bank.loopRate(); }
    static uint32_t axFrames() { return Present::UiSoundBank::axFrames(); }
    // How many of the events look had, and the bytes they take.
    int count() const { return m_bank.count(); }
    size_t bytes() const { return m_bank.bytes(); }
    // A sound's samples and its frames, null and 0 for one look didn't have. With the tail on, the frames after the
    // last are zeros.
    const int16_t* samples(Sound sound) const { return m_bank.samples(static_cast<int>(sound)); }
    uint32_t frames(Sound sound) const { return m_bank.frames(static_cast<int>(sound)); }
    // The voice the last sound went on, and whether it was still playing one and cut it off.
    unsigned lastVoice() const { return m_bank.lastVoice(); }
    bool lastCut() const { return m_bank.lastCut(); }
    // With AUDIO_SOUND_TRACE=1, a line about load(), a line about the last play, and lines for the
    // plays that ended and the holds on the trace alarm's core since the last call. Empty with the
    // trace off.
    const std::string& traceStart() const { return m_bank.traceStart(); }
    const std::string& traceLine() const { return m_bank.traceLine(); }
    std::vector<std::string> traceDue() { return m_bank.traceDue(); }

private:
    Present::UiSoundBank m_bank;
};

} // namespace BiscottiWeb
