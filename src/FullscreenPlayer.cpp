#include "Messages.h"

#include "FullscreenPlayer.h"
#include "OwnText.h"

#include "LoadingIcon.h"
#include "ToolbarMv.h"

#include <algorithm>
#include <vpad/input.h>

namespace BiscottiWeb {

namespace {

namespace MT = Present::MediaToolbar;
namespace MC = Present::MediaControls;
namespace T = browser_ui::ToolbarMv;
namespace L = browser_ui::LoadingIcon;

constexpr float kWidth = 854;
constexpr float kHeight = 480;

// The CC button sits over the bar's right end, above Display along the bottom and under it at the
// top, in the GamePad's pixels.
constexpr MT::Box kCcBottom { 778, 384, 72, 40 };
constexpr MT::Box kCcTop { 778, 56, 72, 40 };
// The settings gear in the quality slot, the bar text's gray, and Invalid's.
constexpr int kGearSize = 30;
constexpr uint32_t kGearColor = 0x323232;
constexpr uint32_t kGearDimColor = 0xbababa;
// The smallest caption font on the TV and on the GamePad, in their pixels.
constexpr double kMinCaptionTv = 24;
constexpr double kMinCaptionGamePad = 20;
// The spinner is the layout drawn at the screen's width over 1280, times this: 0.6 on the TV and 0.4
// on the GamePad, which measures 80 px across and 54 in the browser's capture.
constexpr float kSpinnerScale = 0.6f;
constexpr float kSpinnerLayoutWidth = 1280;

// Each button's animations go to the panes of its group, in MediaToolbar::Button's order.
constexpr int kButtonGroups[MT::kButtons] = { T::Group_Quit, T::Group_Play, T::Group_HQ, T::Group_ScreenSize, T::Group_Display };

int barAnimation(MT::BarAnim anim, bool top)
{
    switch (anim) {
    case MT::BarAnim::FrameIn:
        return top ? T::Anim_FrameInT : T::Anim_FrameInB;
    case MT::BarAnim::FrameOut:
        return top ? T::Anim_FrameOutT : T::Anim_FrameOutB;
    case MT::BarAnim::Move:
        break;
    }
    return top ? T::Anim_BtoT : T::Anim_TtoB;
}

// The buttons bind no KeyDecideT, so a key press plays KeyDecideB with the bar at either edge.
int buttonAnimation(MT::ButtonAnim anim, bool top)
{
    switch (anim) {
    case MT::ButtonAnim::Select:
        return top ? T::Anim_SelectT : T::Anim_SelectB;
    case MT::ButtonAnim::Unselect:
        return top ? T::Anim_UnselectT : T::Anim_UnselectB;
    case MT::ButtonAnim::Decide:
        return top ? T::Anim_DecideT : T::Anim_DecideB;
    case MT::ButtonAnim::KeyDecide:
        return T::Anim_KeyDecideB;
    default:
        return -1;
    }
}

} // namespace

FullscreenPlayer::FullscreenPlayer()
    : m_bar(T::kLayout)
    , m_spinner(L::kLayout)
{
    m_spinner.setPatternMaps(true);
    m_bar.setText(T::T_TextQuit, stockText("Epub_Toolbar_QuitBtn"));
    m_bar.setText(T::T_TextHQ, ownText("Own_Player_HQ"));
    // The knob's x counts from the timeline's own origin, which doesn't move across.
    m_timelineX = m_bar.origin(T::N_PosTimeLine, kWidth / 2, kHeight / 2).x;
    for (int on = 0; on < 2; ++on)
        m_ccArt[on] = CaptionOverlay::buttonImage(on, static_cast<int>(kCcBottom.width), static_cast<int>(kCcBottom.height));
    m_gearArt[0] = CaptionOverlay::gearImage(kGearSize, kGearSize, kGearColor);
    m_gearArt[1] = CaptionOverlay::gearImage(kGearSize, kGearSize, kGearDimColor);
    for (int button = 0; button < PlayerTransport::kButtons; ++button) {
        for (int lit = 0; lit < 2; ++lit)
            m_transportArt[button][lit] = CaptionOverlay::transportImage(button, lit, static_cast<int>(PlayerTransport::kWidth),
                static_cast<int>(PlayerTransport::kHeight));
    }
}

void FullscreenPlayer::setSpinnerStock(bool on)
{
    m_spinnerStock = on;
    m_spinner.setPatternMaps(on);
    m_spinnerDirty = true;
}

void FullscreenPlayer::open(const Biscotti::MediaElement& element, bool tvOnly, double now, bool hqButton, bool menu)
{
    m_toolbar.open(element, now, tvOnly, hqButton);
    m_toolbar.setMenuSlot(menu);
    m_menu = menu;
    m_captionsMenu = false;
    m_bar.setText(T::T_TextHQ, menu ? "" : ownText("Own_Player_HQ"));
    m_open = true;
    m_barDirty = true;
    m_spinnerDirty = true;
    m_zoom = 1;
    m_spin = { };
    m_now = now;
    m_touching = false;
    m_touchOnCc = false;
    m_touchOnTransport = -1;
    m_transportPresses.clear();
    m_cues.clear();
    m_hover = 0;
    m_lastTrack = 0;
    pose(now);
}

void FullscreenPlayer::close()
{
    m_toolbar = { };
    m_open = false;
    m_zoom = 1;
    for (auto& captions : m_captions)
        captions.update({ }, 0, 0, 0);
    m_ccCommands.clear();
    m_transport = { };
    m_transportPresses.clear();
    m_cues.clear();
    m_touchOnTransport = -1;
    m_pointerShown = false;
    if (hoveredButton(m_hover) >= 0)
        m_barDirty = true;
    m_hover = 0;
}

void FullscreenPlayer::setTvOnly(bool tvOnly, double now)
{
    if (!m_open)
        return;
    m_toolbar.setTop(tvOnly, now);
}

bool FullscreenPlayer::update(const Biscotti::MediaElement& element, const MC::Spinner& spinner, double now)
{
    if (!m_open)
        return false;
    // The toolbar keeps the one copy of the element, so the CC state it had is read before it takes this one.
    int tracksWas = m_toolbar.element().captionTracks;
    int trackWas = m_toolbar.element().captionTrack;
    m_toolbar.update(element, now);
    auto was = m_pose;
    bool spinnerChanged = spinner.phase != m_spin.phase || spinner.frame != m_spin.frame;
    m_spin = spinner;
    m_now = now;
    pose(now);
    bool ccWasShown = m_captionsOn && tracksWas > 0 && !m_pose.hidden;
    bool ccWas = ccWasShown && trackWas >= 0;
    if (element.captionTrack >= 0)
        m_lastTrack = element.captionTrack;
    bool captionsChanged = ccWasShown != ccShown() || ccWas != (ccShown() && element.captionTrack >= 0);
    const std::vector<Biscotti::MediaCue> none;
    auto& cues = m_captionsOn ? element.cues : none;
    auto tv = Present::Captions::fitPicture(element.videoWidth, element.videoHeight, m_tvWidth, m_tvHeight, m_zoom);
    captionsChanged = m_captions[0].update(cues, tv.width, tv.height, kMinCaptionTv) || captionsChanged;
    auto pad = Present::Captions::fitPicture(element.videoWidth, element.videoHeight, kWidth, kHeight, m_zoom);
    captionsChanged = m_captions[1].update(tvOnly() ? none : cues, pad.width, pad.height, kMinCaptionGamePad) || captionsChanged;
    bool transportChanged = !(m_transport == m_transportDrawn);
    m_transportDrawn = m_transport;
    return spinnerChanged || captionsChanged || transportChanged || !(m_pose == was);
}

bool FullscreenPlayer::takesY() const
{
    return m_open && m_captionsOn && m_toolbar.element().captionTracks > 0;
}

bool FullscreenPlayer::ccShown() const
{
    return takesY() && !m_pose.hidden;
}

double FullscreenPlayer::coverTop() const
{
    double top = 0;
    if (!m_pose.hidden)
        top = MT::kTouchTop;
    if (tvOnly())
        return top;
    if (ccShown() || (!m_pose.hidden && m_transport.any()))
        top = top > 0 ? std::min(top, PlayerTransport::kBottomY) : PlayerTransport::kBottomY;
    return top;
}

MT::Box FullscreenPlayer::ccBox() const
{
    return tvOnly() ? kCcTop : kCcBottom;
}

bool FullscreenPlayer::ccAt(int x, int y) const
{
    auto box = ccBox();
    return ccShown() && x >= box.x && x < box.x + box.width && y >= box.y && y < box.y + box.height;
}

// Off when a track shows, and back on to the one that showed last.
void FullscreenPlayer::toggleCaptions(Biscotti::MediaInput from)
{
    int pick = m_toolbar.element().captionTrack >= 0 ? -1 : std::clamp(m_lastTrack, 0, std::max(0, m_toolbar.element().captionTracks - 1));
    m_ccCommands.push_back({ Biscotti::MediaCommand::Captions, static_cast<double>(pick), from });
}

int FullscreenPlayer::transportAt(int x, int y) const
{
    if (!m_open || m_pose.hidden)
        return -1;
    return PlayerTransport::buttonAt(m_transport, tvOnly(), x, y);
}

uint32_t FullscreenPlayer::targetAt(int x, int y) const
{
    int transport = transportAt(x, y);
    if (transport >= 0)
        return 1 + transport;
    if (ccAt(x, y))
        return 5;
    if (m_pose.hidden)
        return 0;
    int button = m_toolbar.buttonAt(x, y);
    return button >= 0 ? 10 + button : 0;
}

const char* FullscreenPlayer::targetName(uint32_t target) const
{
    if (target >= 1 && target <= 4)
        return PlayerTransport::name(static_cast<PlayerTransport::Button>(target - 1));
    if (target == 5)
        return "CC";
    static const char* const names[] = { "Quit", "Play", "HQ", "ScreenSize", "Display" };
    if (target >= 10 && target < 10 + MT::kButtons)
        return m_menu && target == 10 + static_cast<int>(MT::Button::Quality) ? "settings" : names[target - 10];
    return "nothing";
}

uint32_t FullscreenPlayer::pointerMove(double x, double y, double now)
{
    if (!m_open)
        return 0;
    PlayerTransport::fromTv(x, y, m_pointerX, m_pointerY);
    m_pointerShown = true;
    m_toolbar.wake(now);
    uint32_t was = m_hover;
    m_hover = targetAt(static_cast<int>(m_pointerX), static_cast<int>(m_pointerY));
    if (hoveredButton(was) != hoveredButton(m_hover))
        m_barDirty = true;
    pose(now);
    return m_hover;
}

void FullscreenPlayer::pointerHide()
{
    m_pointerShown = false;
    m_hover = 0;
}

void FullscreenPlayer::pointerClick(double x, double y, double now)
{
    if (!m_open)
        return;
    double padX, padY;
    PlayerTransport::fromTv(x, y, padX, padY);
    bool woke = m_toolbar.wake(now);
    pose(now);
    if (woke)
        return;
    int px = static_cast<int>(padX), py = static_cast<int>(padY);
    if (!takesTouch(px, py) || m_touching)
        return;
    touch(px, py, now);
    release(now);
}

std::vector<MC::Cue> FullscreenPlayer::takeCues()
{
    auto out = m_toolbar.takeCues();
    out.insert(out.end(), m_cues.begin(), m_cues.end());
    m_cues.clear();
    return out;
}

std::vector<MC::Controls::Out> FullscreenPlayer::takeCommands()
{
    auto out = m_toolbar.takeCommands();
    out.insert(out.end(), m_ccCommands.begin(), m_ccCommands.end());
    m_ccCommands.clear();
    return out;
}

bool FullscreenPlayer::takesTouch(int x, int y) const
{
    return m_open && (!tvOnly() || y < MT::kTouchHeight || ccAt(x, y) || transportAt(x, y) >= 0);
}

const char* FullscreenPlayer::partName(int x, int y) const
{
    if (ccAt(x, y))
        return "CC";
    int transport = transportAt(x, y);
    if (transport >= 0)
        return PlayerTransport::name(static_cast<PlayerTransport::Button>(transport));
    static const char* const names[] = { "Quit", "Play", "HQ", "ScreenSize", "Display" };
    int button = m_toolbar.buttonAt(x, y);
    if (m_menu && button == static_cast<int>(MT::Button::Quality))
        return "settings";
    return button >= 0 && button < 5 ? names[button] : "bar";
}

// A touch that goes down on CC is CC's until it lifts, and turns the cues off or on if it lifts there.
void FullscreenPlayer::touch(int x, int y, double now)
{
    if (!m_touching) {
        m_touching = true;
        m_touchOnCc = ccAt(x, y);
        m_touchOnTransport = m_touchOnCc ? -1 : transportAt(x, y);
        if (m_touchOnTransport >= 0)
            m_cues.push_back(MC::Cue::TouchOn);
        // These touches don't reach the toolbar, so its 15 s start over here.
        if (m_touchOnCc || m_touchOnTransport >= 0)
            m_toolbar.wake(now);
    }
    if (m_touchOnTransport >= 0) {
        m_transportLift[0] = x;
        m_transportLift[1] = y;
        return;
    }
    if (m_touchOnCc) {
        m_ccLift[0] = x;
        m_ccLift[1] = y;
        return;
    }
    m_toolbar.touch(x, y, now);
}

void FullscreenPlayer::release(double now)
{
    if (m_touchOnCc || m_touchOnTransport >= 0)
        m_toolbar.wake(now);
    // A transport button goes when the touch lifts on it.
    if (m_touchOnTransport >= 0) {
        if (transportAt(m_transportLift[0], m_transportLift[1]) == m_touchOnTransport)
            m_transportPresses.push_back(static_cast<PlayerTransport::Button>(m_touchOnTransport));
    }
    // With two tracks or more and a menu, CC asks for the track list.
    else if (m_touchOnCc && ccAt(m_ccLift[0], m_ccLift[1]) && m_menu && m_toolbar.element().captionTracks > 1)
        m_captionsMenu = true;
    else if (m_touchOnCc && ccAt(m_ccLift[0], m_ccLift[1]))
        toggleCaptions(Biscotti::MediaInput::Touch);
    else if (!m_touchOnCc)
        m_toolbar.release(now);
    m_touching = false;
    m_touchOnCc = false;
    m_touchOnTransport = -1;
}

void FullscreenPlayer::keys(const VPADStatus& status, double now)
{
    MT::Keys keys;
    keys.a = status.hold & VPAD_BUTTON_A;
    keys.b = status.hold & VPAD_BUTTON_B;
    keys.x = status.hold & VPAD_BUTTON_X;
    keys.l = status.hold & VPAD_BUTTON_L;
    keys.r = status.hold & VPAD_BUTTON_R;
    keys.left = status.hold & VPAD_BUTTON_LEFT;
    keys.right = status.hold & VPAD_BUTTON_RIGHT;
    keys.stickPress = status.hold & VPAD_BUTTON_STICK_L;
    keys.plus = status.hold & VPAD_BUTTON_PLUS;
    keys.stickX = std::clamp(static_cast<double>(status.leftStick.x), -1.0, 1.0);
    m_toolbar.keys(keys, now);
    if ((status.trigger & VPAD_BUTTON_Y) && takesY())
        toggleCaptions(Biscotti::MediaInput::Button);
    for (bool right : { false, true }) {
        if (!m_shoulders || !(status.trigger & (right ? VPAD_BUTTON_ZR : VPAD_BUTTON_ZL)))
            continue;
        int button = PlayerTransport::shoulderButton(m_transport, right);
        if (button >= 0)
            m_transportPresses.push_back(static_cast<PlayerTransport::Button>(button));
    }
}

void FullscreenPlayer::cancel(double now)
{
    if (m_open)
        m_toolbar.cancel(now);
    m_touching = false;
    m_touchOnCc = false;
    m_touchOnTransport = -1;
}

bool FullscreenPlayer::animating() const
{
    if (!m_open)
        return false;
    auto pose = m_toolbar.pose(m_now);
    auto later = m_toolbar.pose(m_now + 1.0 / 60);
    return !(pose == later) || m_spin.phase != MC::Spinner::Phase::Hidden;
}

void FullscreenPlayer::pose(double now)
{
    auto pose = m_toolbar.pose(now);
    m_zoom = pose.zoom;
    bool barSame = !m_barDirty && pose == m_pose;
    bool spinSame = !m_spinnerDirty && m_spin.phase == m_spinPosed.phase && m_spin.frame == m_spinPosed.frame;
    m_barDirty = false;
    m_spinnerDirty = false;
    m_spinPosed = m_spin;
    if (barSame && spinSame)
        return;
    m_pose = pose;
    if (!barSame)
        poseBar(pose);
    if (!spinSame)
        poseSpinner();
}

// The bar's button a target is, or -1.
int FullscreenPlayer::hoveredButton(uint32_t target)
{
    return target >= 10 && target < 10 + MT::kButtons ? static_cast<int>(target) - 10 : -1;
}

void FullscreenPlayer::poseBar(const Present::MediaToolbar::Pose& pose)
{
    ++m_barPoses;
    bool top = pose.top;
    m_bar.reset();
    m_bar.animate(barAnimation(pose.bar, top), pose.barFrame);
    // P_InvalidPlay's dark cover is clear at KeyInvalid's first frame.
    m_bar.animate(T::Anim_KeyInvalid, 0, T::Group_KeyInvalid);
    for (int index = 0; index < MT::kButtons; ++index) {
        auto& button = pose.buttons[index];
        // A Wii Remote's pointer over a button lights it the way a held touch does.
        if (button.anim == MT::ButtonAnim::Rest && pointerShown() && index == hoveredButton(m_hover)) {
            m_bar.animate(buttonAnimation(MT::ButtonAnim::Select, top), MT::kSelectFrames, kButtonGroups[index]);
            continue;
        }
        if (button.anim == MT::ButtonAnim::KeyInvalid) {
            // Only play has the cover.
            if (index == static_cast<int>(MT::Button::Play))
                m_bar.animate(T::Anim_KeyInvalid, button.frame, T::Group_KeyInvalid);
            continue;
        }
        int anim = buttonAnimation(button.anim, top);
        if (anim >= 0)
            m_bar.animate(anim, button.frame, kButtonGroups[index]);
    }
    // BtoT and TtoB swap the Display icons. They win over Display's own Decide while the bar moves,
    // and FrameInT and FrameOutT don't swap them, so a bar that opened at the top takes BtoT's end.
    static const std::vector<int> displayIcons { T::P_PictDisplay_00, T::P_PictDisplay_01 };
    if (pose.bar == MT::BarAnim::Move)
        m_bar.animate(barAnimation(pose.bar, top), pose.barFrame, displayIcons);
    else
        m_bar.animate(pose.displayDown ? T::Anim_BtoT : T::Anim_TtoB, -1, displayIcons);
    // A button that can't be used dims its icon and stops toggling.
    if (pose.playInvalid)
        m_bar.animate(T::Anim_Invalid, -1, T::Group_StatePlay);
    else
        m_bar.animate(T::Anim_Toggle, pose.playToggle, T::Group_StatePlay);
    if (pose.screenSizeInvalid)
        m_bar.animate(T::Anim_Invalid, -1, T::Group_StateSS);
    else
        m_bar.animate(T::Anim_Toggle, pose.screenSizeToggle, T::Group_StateSS);

    // The quality slot: HQ, or the plain filler with the HD badge over it or not.
    m_bar.setVisible(T::N_HQ, pose.hq);
    m_bar.setVisible(T::N_TimeLineBase_01, !pose.hq);
    m_bar.setVisible(T::P_PictHD, pose.hdBadge);
    // The settings button keeps HQ's frame and presses, with the gear drawn over it in emit().
    if (pose.menu)
        m_bar.setVisible(T::P_PictHD, false);

    switch (pose.knob) {
    case MT::KnobAnim::Select:
        m_bar.animate(T::Anim_SelectCf, pose.knobFrame, T::Group_BtnCf);
        break;
    case MT::KnobAnim::UnselectCf:
        m_bar.animate(T::Anim_UnselectCf, pose.knobFrame, T::Group_BtnCf);
        break;
    case MT::KnobAnim::Valid:
        m_bar.animate(T::Anim_ValidCf, -1, T::Group_BtnCf);
        break;
    case MT::KnobAnim::Rest:
        break;
    }
    m_bar.setX(T::P_BtnCfS, static_cast<float>(pose.knobX) - m_timelineX);
    // The played and buffered bars grow from the timeline's left end, and a window thinner than a
    // pixel draws nothing.
    m_bar.setWidth(T::W_ProgBar, static_cast<float>(pose.played));
    m_bar.setVisible(T::W_ProgBar, pose.played >= 1);
    m_bar.setWidth(T::W_LoadProg, static_cast<float>(pose.buffered));
    m_bar.setVisible(T::W_LoadProg, pose.buffered >= 1);
    m_bar.setText(T::T_CurrentTime, pose.currentTime);
    m_bar.setText(T::T_TotalTime, pose.totalTime);
}

void FullscreenPlayer::poseSpinner()
{
    m_spinner.reset();
    switch (m_spin.phase) {
    case MC::Spinner::Phase::In:
        m_spinner.animate(L::Anim_In, static_cast<float>(m_spin.frame));
        break;
    case MC::Spinner::Phase::Loop:
        m_spinner.animate(L::Anim_In);
        m_spinner.animate(L::Anim_Default, static_cast<float>(m_spin.frame));
        break;
    case MC::Spinner::Phase::Out:
        m_spinner.animate(L::Anim_Out, static_cast<float>(m_spin.frame));
        break;
    case MC::Spinner::Phase::Hidden:
        break;
    }
}

void FullscreenPlayer::emit(bool tv, std::vector<Quad>& quads, int screenWidth, int screenHeight)
{
    if (!m_open)
        return;
    // The spinner goes on each screen with the picture, in its middle, and the bar over it.
    bool picture = tv || !tvOnly();
    if (tv) {
        m_tvWidth = screenWidth;
        m_tvHeight = screenHeight;
    }
    // The cues go under the spinner and the bar, and on the GamePad lift clear of the bar's row while
    // it shows.
    if (picture) {
        auto& captions = m_captions[tv ? 0 : 1];
        auto at = Present::Captions::fitPicture(m_toolbar.element().videoWidth, m_toolbar.element().videoHeight, screenWidth, screenHeight, m_zoom);
        // The cues clear the bar and the CC and skip row over it, wherever each shows: on the GamePad,
        // and on the TV while the bar is copied there.
        double lift = 0;
        double cover = coverTop();
        if (cover > 0 && (!tv || (pointerShown() && !m_pose.hidden)))
            lift = Present::Captions::liftFor(captions.y() + captions.height(), cover * (tv ? screenHeight / kHeight : 1) - at.y);
        captions.emit(quads, at.x, at.y, 1, 1, lift);
    }
    if (picture && m_spin.phase != MC::Spinner::Phase::Hidden) {
        float x = screenWidth / 2.0f;
        float y = screenHeight / 2.0f;
        size_t first = quads.size();
        m_spinner.emit(quads, x, y);
        if (m_spinnerStock) {
            float scale = kSpinnerScale * screenWidth / kSpinnerLayoutWidth;
            for (size_t index = first; index < quads.size(); ++index) {
                for (int corner = 0; corner < 4; ++corner) {
                    quads[index].x[corner] = x + (quads[index].x[corner] - x) * scale;
                    quads[index].y[corner] = y + (quads[index].y[corner] - y) * scale;
                }
            }
        }
    }
    // The TV gets a copy of the bar while a Wii Remote points at it, drawn in the GamePad's pixels
    // and stretched to the TV's, which have the same shape.
    bool barHere = !tv || (pointerShown() && !m_pose.hidden);
    if (!barHere)
        return;
    double sx = tv ? screenWidth / kWidth : 1;
    double sy = tv ? screenHeight / kHeight : 1;
    size_t first = quads.size();
    m_bar.emit(quads, kWidth / 2, kHeight / 2);
    if (tv) {
        for (size_t index = first; index < quads.size(); ++index) {
            for (int corner = 0; corner < 4; ++corner) {
                quads[index].x[corner] = static_cast<float>(quads[index].x[corner] * sx);
                quads[index].y[corner] = static_cast<float>(quads[index].y[corner] * sy);
            }
        }
    }
    emitOverlays(quads, sx, sy);
}

void FullscreenPlayer::emitOverlays(std::vector<Quad>& quads, double sx, double sy)
{
    if (m_pose.menu) {
        auto slot = m_bar.paneRect(T::N_HQ, kWidth / 2, kHeight / 2);
        float x = slot.x + (slot.width - kGearSize) / 2.0f;
        float y = slot.y + (slot.height - kGearSize) / 2.0f;
        emitImage(quads, m_gearArt[m_pose.menuInvalid], x * sx, y * sy, kGearSize * sx, kGearSize * sy);
    }
    if (ccShown()) {
        auto box = ccBox();
        emitImage(quads, m_ccArt[m_toolbar.element().captionTrack >= 0], box.x * sx, box.y * sy, box.width * sx, box.height * sy);
    }
    if (m_pose.hidden)
        return;
    for (int button = 0; button < PlayerTransport::kButtons; ++button) {
        if (!m_transport.button[button])
            continue;
        auto box = PlayerTransport::box(static_cast<PlayerTransport::Button>(button), tvOnly());
        bool lit = m_touchOnTransport == button || (pointerShown() && m_hover == static_cast<uint32_t>(1 + button));
        emitImage(quads, m_transportArt[button][lit], box.x * sx, box.y * sy, box.width * sx, box.height * sy);
    }
}

} // namespace BiscottiWeb
