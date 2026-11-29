// The console browser's full-screen video player: the picture on the TV, and on the GamePad either
// the picture under ToolbarMv along the bottom or, with the video on the TV alone, the page with the
// bar along the top. LoadingIcon turns in the middle of each screen showing the picture while
// playback waits. Present::MediaToolbar says what the bar does. This poses the layouts from it and
// hands on the touches, the buttons and what the bar asks for, on the thread that drives the page.

#pragma once

#include "CaptionOverlay.h"
#include "MediaToolbar.h"
#include "PlayerTransport.h"
#include "Scene.h"
#include "BiscottiBrowsing.h"

#include <cstdint>
#include <utility>
#include <vector>

struct VPADStatus;

namespace BiscottiWeb {

class FullscreenPlayer {
public:
    FullscreenPlayer();

    bool isOpen() const { return m_open; }
    // The element it plays, 0 while closed.
    uint64_t element() const { return m_open ? m_toolbar.element().id : 0; }
    // The video is on the TV alone, with the page and the bar at the top on the GamePad.
    bool tvOnly() const { return m_toolbar.top(); }
    // R is held long enough that the element was asked to play at double speed, or its maxRate when
    // that's less, and the rate letting go asks for again.
    bool fast() const { return m_open && m_toolbar.fast(); }
    double rateBeforeFast() const { return m_toolbar.rateBeforeFast(); }
    // How much bigger than fitted the picture draws, for Screen::setVideoBox.
    double zoom() const { return m_zoom; }
    // How many times the bar's layout was posed, for the cost test.
    unsigned barPoses() const { return m_barPoses; }

    // menu makes the quality slot the settings button, and + open it, in place of HQ.
    void open(const Biscotti::MediaElement&, bool tvOnly, double now, bool hqButton, bool menu);
    // Each loop before update(): whether the settings menu has anything for the element.
    void setMenuUsable(bool usable) { m_toolbar.setMenuUsable(usable); }
    // Each loop before update(): which of the transport row shows, from the page's lists and media
    // session.
    void setTransport(const PlayerTransport::Shown& shown) { m_transport = shown; }
    // The transport buttons pressed since the last call, by a touch or a Wii Remote's click.
    std::vector<PlayerTransport::Button> takeTransport() { return std::exchange(m_transportPresses, { }); }
    // A Wii Remote's pointer at x, y, 0 to 1 across the TV, moved: the bar comes back, and while the
    // pointer shows the TV gets a copy of the bar to point at. Says what's under it: 0 for nothing,
    // else a number for each button, for the remote's hover pulse.
    uint32_t pointerMove(double x, double y, double now);
    // The pointer went off the TV, or the remote stopped pointing.
    void pointerHide();
    bool pointerShown() const { return m_open && m_pointerShown; }
    // A Wii Remote's click at x, y across the TV: what a tap there on the GamePad's bar does.
    void pointerClick(double x, double y, double now);
    // What a hover target is, for the log.
    const char* targetName(uint32_t target) const;
    // CC on a video with two tracks or more asked for the track list since the last call.
    bool takeCaptionsMenu() { return std::exchange(m_captionsMenu, false); }
    // Subtitles and captions over the picture on each screen, and on the GamePad a CC button over
    // the bar's end and Y to turn them off and on, for a video with any. BISCOTTI_WEB_CAPTIONS.
    void setCaptions(bool on) { m_captionsOn = on; }
    // Y turns the cues off and on: the video has subtitles or captions.
    bool takesY() const;
    // ZL and ZR are previous and next while the row has them, so the page doesn't take them too.
    bool takesZl() const { return m_open && m_shoulders && PlayerTransport::shoulderButton(m_transport, false) >= 0; }
    bool takesZr() const { return m_open && m_shoulders && PlayerTransport::shoulderButton(m_transport, true) >= 0; }
    void setShoulders(bool on) { m_shoulders = on; }
    void close();
    // The page asked for the video on the TV alone, or on both screens: it follows the Display
    // button, which takeActions() says.
    void setTvOnly(bool tvOnly, double now);

    // Each loop with the element's state and the spinner its inline controls keep. True when what
    // the player draws changed.
    bool update(const Biscotti::MediaElement&, const Present::MediaControls::Spinner&, double now);

    // A GamePad touch at x, y in its pixels takes the bar: all of them with the picture on the
    // GamePad, only those on the bar with the page there.
    bool takesTouch(int x, int y) const;
    // The button at x, y by the stock layout's group name, CC, or "bar" for none, for the log.
    const char* partName(int x, int y) const;
    void touch(int x, int y, double now);
    void release(double now);
    // The buttons and the left stick, each loop the GamePad reads.
    void keys(const VPADStatus&, double now);
    // HOME, the power button or the GamePad going away.
    void cancel(double now);

    std::vector<Present::MediaControls::Controls::Out> takeCommands();
    std::vector<Present::MediaControls::Cue> takeCues();
    std::vector<bool> takeBarMoves() { return m_toolbar.takeBarMoves(); }
    std::vector<Present::MediaToolbar::Action> takeActions() { return m_toolbar.takeActions(); }
    Biscotti::MediaInput lastInput() const { return m_toolbar.lastInput(); }

    // The quads over the picture on a screen: the spinner, and on the GamePad the bar.
    void emit(bool tv, std::vector<Quad>&, int screenWidth, int screenHeight);

    // Whether an animation is still going, so the next loop draws again.
    bool animating() const;

    // The spinner at the size and with the pattern the browser draws it with, or at the layout's own
    // size with no pattern. On to start with.
    void setSpinnerStock(bool on);

private:
    void pose(double now);
    void poseBar(const Present::MediaToolbar::Pose&);
    static int hoveredButton(uint32_t target);
    void poseSpinner();
    bool ccShown() const;
    bool ccAt(int x, int y) const;
    Present::MediaControls::Box ccBox() const;
    // Where the cues must stay above, in the GamePad's pixels, or 0 with nothing at the bottom.
    double coverTop() const;
    void toggleCaptions(Biscotti::MediaInput);
    // The transport button showing at x, y in the GamePad's pixels while the bar does, -1 for none.
    int transportAt(int x, int y) const;
    uint32_t targetAt(int x, int y) const;
    // CC and the transport row at sx, sy screen pixels to each of the bar's.
    void emitOverlays(std::vector<Quad>&, double sx, double sy);

    Present::MediaToolbar::Toolbar m_toolbar;
    bool m_open { false };
    double m_zoom { 1 };
    Scene m_bar;
    Scene m_spinner;
    bool m_spinnerStock { true };
    float m_timelineX { 0 };
    Present::MediaToolbar::Pose m_pose;
    // The bar and the spinner are posed again only when their pose differs from the last one, or
    // after a start or a new look.
    bool m_barDirty { true };
    bool m_spinnerDirty { true };
    Present::MediaControls::Spinner m_spinPosed;
    unsigned m_barPoses { 0 };
    Present::MediaControls::Spinner m_spin;
    double m_now { 0 };

    bool m_captionsOn { true };
    bool m_shoulders { true };
    // On the TV and on the GamePad, and the TV's size as the last emit had it.
    CaptionOverlay m_captions[2];
    int m_tvWidth { 1280 };
    int m_tvHeight { 720 };
    Image m_ccArt[2];
    // The settings gear, lit and dim, and whether the slot has it.
    Image m_gearArt[2];
    bool m_menu { false };
    bool m_captionsMenu { false };
    // A touch that went down on CC, and whether one is down at all.
    bool m_touching { false };
    bool m_touchOnCc { false };
    int m_ccLift[2] { };
    // The track CC turns back on, the last one showing.
    int m_lastTrack { 0 };
    std::vector<Present::MediaControls::Controls::Out> m_ccCommands;

    PlayerTransport::Shown m_transport;
    // What the last update drew of it.
    PlayerTransport::Shown m_transportDrawn;
    // Each button's art, at rest and lit.
    Image m_transportArt[PlayerTransport::kButtons][2];
    // The button a touch went down on, -1 for none, and where it is now.
    int m_touchOnTransport { -1 };
    int m_transportLift[2] { };
    std::vector<PlayerTransport::Button> m_transportPresses;
    std::vector<Present::MediaControls::Cue> m_cues;
    // A Wii Remote pointing at the TV, in the GamePad's pixels, and what it's over.
    bool m_pointerShown { false };
    double m_pointerX { 0 };
    double m_pointerY { 0 };
    uint32_t m_hover { 0 };
};

} // namespace BiscottiWeb
