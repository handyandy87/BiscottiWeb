// SettingsScreen.h's drawing: the page's scenes posed from the view, the column moved by the scroll,
// and the touch areas from the B_ panes. Nothing is clipped, as the layouts have no mask, so the
// column shows at the sides of the title's curved bottom above the viewport, and below it down to
// the bottom of the screen.

#include "Messages.h"

#include "SettingsScreen.h"
#include "OwnText.h"

#include "AdListUpdate.h"

#include "BtnBasic_00.h"
#include "BtnCheck_01.h"
#include "BtnCornerLB.h"
#include "BtnCornerRB.h"
#include "BtnHelp.h"
#include "BtnScrollBar_01.h"
#include "Config.h"
#include "ConfigPassword.h"
#include "ConfigProxy.h"
#include "MainDrc.h"
#include "TextMeasure.h"
#include "Title_00.h"
#include "WdwCheck.h"
#include "WdwTextProxy.h"

#include <algorithm>
#include <cairo.h>
#include <cmath>

namespace BiscottiWeb {

namespace {

namespace C = browser_ui::Config;
namespace X = browser_ui::ConfigProxy;
namespace P = browser_ui::ConfigPassword;
namespace K = browser_ui::BtnCheck_01;
namespace B = browser_ui::BtnBasic_00;
namespace H = browser_ui::BtnHelp;
namespace L = browser_ui::BtnCornerLB;
namespace R = browser_ui::BtnCornerRB;
namespace S = browser_ui::BtnScrollBar_01;
namespace W = browser_ui::WdwCheck;
namespace F = browser_ui::WdwTextProxy;
namespace T = browser_ui::Title_00;
namespace M = browser_ui::MainDrc;

constexpr double kFramesPerMs = 60 / 1000.0;
constexpr float kRootX = 427;
constexpr float kRootY = 240;
// The longest way in, the pages', the title's and the scroll bar's. The corners' is 19.
constexpr float kInFrames = 20;
// BtnCheck_01's CheckOn, the engine button's check coming on.
constexpr float kCheckFrames = 8;
// The way out, Config's Out and the others' 20 frames, on the same panes as the way in.
constexpr float kOutFrames = 20;
// How much of the column shows, from its top at scroll 0.
constexpr float kViewport = 368;
// N_Config's y at scroll 0 on the main page, which puts the column's top at screen y 78, under the
// title, and on the proxy page, where N_Config hangs from its middle, which puts its top at 80.
constexpr float kMainColumnY = -162;
constexpr float kProxyColumnY = 210;
// Where the proxy and logins pages' columns start on screen.
constexpr float kProxyWindowTop = 80;
// How far the scroll bar's ends sit from its middle in its length pose, 0 on the main page and -70
// on the proxy page, which has Confirm under the bar.
constexpr float kMainBarEnd = 197;
constexpr float kProxyBarEnd = 162;
// Space between the Ad Blocking group's two blocks, and after the group, as between the stock
// Developer Tools and Version Information windows.
constexpr float kAdBlockGap = 32;
const char* const kEllipsis = "\xe2\x80\xa6";
const char* const kDot = "\xe2\x97\x8f";

enum class Kind {
    Check,
    Basic,
    Help,
    Box,
    Field,
};

// A touchable part in a column: the part pane, what it is and the B_ pane its touches land on.
struct Row {
    int pane;
    Kind kind;
    SettingsItem item;
};

constexpr Row kMainRows[] = {
    { C::L_Google, Kind::Check, SettingsItem::Google },
    { C::L_Yahoo, Kind::Check, SettingsItem::Yahoo },
    { C::L_HelpSe, Kind::Help, SettingsItem::HelpEngine },
    { C::L_BtnCookie, Kind::Basic, SettingsItem::Cookies },
    { C::L_HelpCookie, Kind::Help, SettingsItem::HelpCookies },
    { C::L_BtnPassword, Kind::Basic, SettingsItem::Passwords },
    { C::L_HelpPassword, Kind::Help, SettingsItem::HelpPasswords },
    { C::L_BtnSaveData, Kind::Basic, SettingsItem::Reset },
    { C::L_HelpSaveData, Kind::Help, SettingsItem::HelpReset },
    { C::L_BtnProxy, Kind::Basic, SettingsItem::Proxy },
    { C::L_HelpProxy, Kind::Help, SettingsItem::HelpProxy },
    { C::L_BtnUserAgent, Kind::Basic, SettingsItem::UserAgent },
    { C::L_BtnWebInspector, Kind::Basic, SettingsItem::DeveloperTools },
    { C::L_HelpVerInfo_00, Kind::Help, SettingsItem::HelpVersion },
};

constexpr Row kProxyRows[] = {
    { X::L_CheckProxy, Kind::Box, SettingsItem::UseProxy },
    { X::L_TWdwServer, Kind::Field, SettingsItem::ProxyServer },
    { X::L_TWdwPort, Kind::Field, SettingsItem::ProxyPort },
    { X::L_CheckAutoLogin, Kind::Box, SettingsItem::UseProxyAuthentication },
    { X::L_TWdwUserName, Kind::Field, SettingsItem::ProxyUser },
    { X::L_TWdwPassWord, Kind::Field, SettingsItem::ProxyPassword },
};

constexpr Row kPasswordRows[] = {
    { P::L_CheckSavePassword, Kind::Box, SettingsItem::SaveLogins },
    { P::L_BtnDeletePassword, Kind::Basic, SettingsItem::DeleteLogins },
};

// The fixed parts' panes in each page's layout.
struct Fixed {
    int bar;
    int back;
    // -1 on the main page, which has no Confirm.
    int confirm;
    int column;
    int scrollArea;
};

Fixed fixedPanes(SettingsPage page)
{
    if (page == SettingsPage::Proxy)
        return { X::L_BtnScrollBar, X::L_BtnCornerLB, X::L_BtnCornerRB, X::N_Config, X::B_ScrollArea };
    if (page == SettingsPage::Passwords)
        return { P::L_BtnScrollBar, P::L_BtnCornerLB, P::L_BtnCornerRB, P::N_Config, P::B_ScrollArea };
    return { C::L_BtnScrollBar, C::L_BtnCornerLB, -1, C::N_Config, C::B_ScrollArea };
}

int boundsOf(Kind kind)
{
    switch (kind) {
    case Kind::Check:
        return K::B_Btn;
    case Kind::Basic:
        return B::B_Btn_00;
    case Kind::Help:
        return H::B_BtnHelp;
    case Kind::Box:
        return W::B_WdwCheck;
    default:
        return F::B_WdwText;
    }
}

// How wide text draws in a text pane's font at its size, the way Scene draws it.
float textWidth(const browser_ui::Layout& layout, int pane, const std::string& text)
{
    const auto& style = layout.texts[layout.panes[pane].text];
    return TextMeasure::advance("sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL, std::max(1.0f, std::nearbyint(style.emPx)), text);
}

// As much of text as fits in width, with an ellipsis after it when it's cut.
std::string cutText(const browser_ui::Layout& layout, int pane, const std::string& text, float width)
{
    if (textWidth(layout, pane, text) <= width)
        return text;
    std::vector<size_t> cuts { 0 };
    for (size_t at = 1; at < text.size() && at < 1024; ++at) {
        if ((static_cast<unsigned char>(text[at]) & 0xc0) != 0x80)
            cuts.push_back(at);
    }
    size_t low = 0;
    size_t high = cuts.size() - 1;
    while (low < high) {
        size_t middle = (low + high + 1) / 2;
        if (textWidth(layout, pane, text.substr(0, cuts[middle]) + kEllipsis) <= width)
            low = middle;
        else
            high = middle - 1;
    }
    return text.substr(0, cuts[low]) + kEllipsis;
}

// A dot for each character of text.
std::string dots(const std::string& text)
{
    std::string out;
    for (unsigned char character : text) {
        if ((character & 0xc0) != 0x80)
            out += kDot;
    }
    return out;
}

// As much of text as fits in width at the size the pane draws at, with an ellipsis after it when it's cut.
std::string cutToWidth(const Scene& scene, int pane, const std::string& text, float width)
{
    if (scene.textWidth(pane, text) <= width)
        return text;
    std::string kept = text;
    while (!kept.empty() && scene.textWidth(pane, kept + kEllipsis) > width) {
        unsigned char last;
        do {
            last = static_cast<unsigned char>(kept.back());
            kept.pop_back();
        } while (!kept.empty() && (last & 0xc0) == 0x80);
    }
    return kept + kEllipsis;
}

// A label or note wider than its box shrinks until it fits, in steps, since the font size rounds to a
// whole even number of pixels. It stops at T_Caution's size, the smallest text ConfigPassword has, and a
// note that may take two lines breaks at a space there, as T_Caution's 40 pixel box holds two of its
// lines. Whatever still doesn't fit is cut.
void fitText(Scene& scene, const browser_ui::Layout& layout, int pane, const std::string& text, bool twoLines)
{
    const auto& caution = P::kLayout.texts[P::kLayout.panes[P::T_Caution].text];
    float floor = std::min(1.0f, caution.emPx / layout.texts[layout.panes[pane].text].emPx);
    float box = scene.width(pane);
    float size = 1;
    scene.setTextSize(pane, size);
    while (size - 0.02f >= floor && scene.textWidth(pane, text) > box)
        scene.setTextSize(pane, size -= 0.02f);
    if (scene.textWidth(pane, text) <= box) {
        scene.setText(pane, text);
        return;
    }
    size_t space = std::string::npos;
    for (size_t at = text.find(' '); twoLines && at != std::string::npos && scene.textWidth(pane, text.substr(0, at)) <= box; at = text.find(' ', at + 1))
        space = at;
    if (space == std::string::npos)
        scene.setText(pane, cutToWidth(scene, pane, text, box));
    else
        scene.setText(pane, text.substr(0, space) + "\n" + cutToWidth(scene, pane, text.substr(space + 1), box));
}

float framesSince(double start, double now)
{
    return static_cast<float>(std::max(0.0, now - start) * kFramesPerMs);
}

// What a button's part plays for the state its touch is in: Select while it's held, then Decide if
// it was used or Unselect if not. With the state motion off, Select holds on its last frame and
// nothing follows. A layout without one of the three passes -1 for it.
void playPress(Scene& part, const PressMotion& press, bool motion, SettingsItem pressedItem, SettingsItem item, double now, int select, int unselect, int decide)
{
    using Kind = PressMotion::Kind;
    if (!motion) {
        if (pressedItem == item)
            part.animate(select);
        return;
    }
    auto animationOf = [&](Kind kind) { return kind == Kind::Select ? select : kind == Kind::Unselect ? unselect : decide; };
    auto pose = press.pose(static_cast<int>(item), now, [&](Kind kind) {
        int animation = animationOf(kind);
        return animation < 0 ? 0.0f : static_cast<float>(part.layout().animations[animation].frames);
    });
    if (pose && animationOf(pose->kind) >= 0)
        part.animate(animationOf(pose->kind), pose->frame);
}

// A row's part posed off, or pressed when the touch is on it.
void poseRow(Scene& column, const Row& row, bool enabled, SettingsItem pressedItem, const PressMotion& press, bool motion, double now)
{
    Scene* part = column.part(row.pane);
    if (!part)
        return;
    auto play = [&](int select, int unselect, int decide) {
        if (enabled)
            playPress(*part, press, motion, pressedItem, row.item, now, select, unselect, decide);
    };
    switch (row.kind) {
    case Kind::Check:
        play(K::Anim_Select, K::Anim_Unselect, K::Anim_Decide);
        break;
    case Kind::Basic:
        if (!enabled)
            part->animate(B::Anim_Invalid);
        play(B::Anim_Select, B::Anim_Unselect, B::Anim_Decide);
        break;
    case Kind::Help:
        play(H::Anim_Select, H::Anim_Unselect, H::Anim_Decide);
        break;
    case Kind::Box:
        if (!enabled)
            part->animate(W::Anim_Invalid);
        play(W::Anim_Select, W::Anim_Unselect, -1);
        break;
    case Kind::Field:
        if (!enabled)
            part->animate(F::Anim_Invalid);
        play(F::Anim_Select, F::Anim_Unselect, -1);
        break;
    }
}

} // namespace

SettingsScreen::SettingsScreen()
    : m_backdrop(M::kLayout)
    , m_main(C::kLayout)
    , m_mainColumn(C::kLayout)
    , m_proxy(X::kLayout)
    , m_proxyColumn(X::kLayout)
    , m_passwords(P::kLayout)
    , m_passwordsColumn(P::kLayout)
    , m_adBlock(P::kLayout)
    , m_trackers(P::kLayout)
    , m_title(T::kLayout)
    , m_thumb(S::kLayout)
{
    m_view.page = SettingsPage::None;
    // Block Ads runs from the top of its window to the bottom of Update List, Also Block Trackers from
    // the top of its window to its bottom, at the layout's own places.
    PaneRect window = m_adBlock.paneRect(P::W_SavePassword, 0, 0);
    PaneRect button = m_adBlock.paneRect(P::L_BtnDeletePassword, 0, 0);
    m_adBlockTop = window.y;
    m_adBlockHeight = button.y + button.height - window.y;
    m_trackersTop = window.y;
    m_groupHeight = m_adBlockHeight + window.height + 2 * kAdBlockGap;
}

Scene& SettingsScreen::fixed()
{
    return m_view.page == SettingsPage::Proxy ? m_proxy : m_view.page == SettingsPage::Passwords ? m_passwords : m_main;
}

Scene& SettingsScreen::column()
{
    return m_view.page == SettingsPage::Proxy ? m_proxyColumn : m_view.page == SettingsPage::Passwords ? m_passwordsColumn : m_mainColumn;
}

const Scene& SettingsScreen::column() const
{
    return m_view.page == SettingsPage::Proxy ? m_proxyColumn : m_view.page == SettingsPage::Passwords ? m_passwordsColumn : m_mainColumn;
}

float SettingsScreen::maxScroll() const
{
    if (m_view.page == SettingsPage::Main)
        return std::max(0.0f, C::kLayout.panes[C::N_Config].height + m_groupHeight - kViewport);
    if (m_view.page == SettingsPage::Proxy)
        return std::max(0.0f, X::kLayout.panes[X::N_Config].height - kViewport);
    // The logins page's few rows fit, so it doesn't scroll.
    return 0;
}

float SettingsScreen::barTravel() const
{
    if (m_view.page == SettingsPage::None)
        return 0;
    float barEnd = m_view.page == SettingsPage::Main ? kMainBarEnd : kProxyBarEnd;
    return 2 * barEnd - S::kLayout.panes[S::B_SlideButton].height;
}

// Where the column scene's root goes for N_Config to land where the scroll puts it, since the
// layout parks it elsewhere.
float SettingsScreen::columnY() const
{
    float scroll = std::clamp(m_view.scroll, 0.0f, maxScroll());
    if (m_view.page == SettingsPage::Proxy)
        return kRootY + kProxyColumnY - scroll - X::kLayout.panes[X::N_Config].y;
    // The logins page's rows sit where the layout puts them, about the screen's middle.
    if (m_view.page == SettingsPage::Passwords)
        return kRootY - scroll;
    return kRootY + kMainColumnY - scroll - C::kLayout.panes[C::N_Config].y;
}

float SettingsScreen::groupCutY() const
{
    return m_mainColumn.paneRect(C::W_VerInfo_00, kRootX, columnY()).y;
}

float SettingsScreen::adBlockY() const
{
    return groupCutY() - m_adBlockTop;
}

float SettingsScreen::trackersY() const
{
    return groupCutY() + m_adBlockHeight + kAdBlockGap - m_trackersTop;
}

bool SettingsScreen::animating() const
{
    return m_view.page != SettingsPage::None && (m_frame < kInFrames || m_pressMoving || m_checkMoving || m_leaving);
}

void SettingsScreen::pose(const SettingsView& view, double now)
{
    // Closing keeps the page it left on screen for the Out animations when the state motion is on.
    if (view.page == SettingsPage::None && m_view.page != SettingsPage::None && m_motion) {
        if (!m_leaving) {
            m_leaving = true;
            m_leaveStart = now;
            m_press.clear();
            m_pressMoving = false;
            m_view.pressed = SettingsItem::None;
            m_view.decided = SettingsItem::None;
        }
        float out = framesSince(m_leaveStart, now);
        if (out < kOutFrames) {
            m_now = now;
            m_frame = out;
            m_areas.clear();
            posePage(out);
            return;
        }
        m_leaving = false;
    } else if (view.page != SettingsPage::None && m_leaving) {
        // Opened again during the Out: the way in starts over.
        m_leaving = false;
        m_start = now;
        m_frame = -1;
    }
    if (view.page != m_view.page)
        m_start = now;
    float frame = std::min(framesSince(m_start, now), kInFrames);
    // What the buttons play follows what the touch held and used since the last pose.
    bool wasMoving = m_pressMoving || m_checkMoving;
    // A new engine picked on the page being shown starts its check coming on.
    if (m_motion && view.page == SettingsPage::Main && m_view.page == SettingsPage::Main && view.engine != m_view.engine
        && view.engine != SearchEngine::Unset)
        m_checkAt = now;
    m_checkMoving = m_motion && view.page == SettingsPage::Main && m_checkAt > 0 && framesSince(m_checkAt, now) < kCheckFrames;
    if (m_motion && view.page != SettingsPage::None) {
        if (view.page != m_view.page)
            m_press.clear();
        int decided = -1;
        if (view.decidedAt != m_decidedSeen) {
            m_decidedSeen = view.decidedAt;
            decided = view.decided == SettingsItem::None ? -1 : static_cast<int>(view.decided);
        }
        m_press.update(view.pressed == SettingsItem::None ? -1 : static_cast<int>(view.pressed), decided, now);
        m_pressMoving = m_press.running(now);
    } else {
        m_press.clear();
        m_pressMoving = false;
    }
    m_now = now;
    if (view == m_view && frame == m_frame && !m_pressMoving && !m_checkMoving && !wasMoving)
        return;
    m_view = view;
    m_frame = frame;
    m_areas.clear();
    if (view.page == SettingsPage::None)
        return;
    posePage(frame);
    makeAreas();
}

void SettingsScreen::posePage(float frame)
{
    m_backdrop.reset();
    for (int pane : { M::N_ScrollIndicators, M::N_Desk, M::N_TouchEffect, M::N_TopBar, M::N_BookmarkPanel, M::N_TabBalloon,
             M::N_Toolbar, M::N_ContextMenu })
        m_backdrop.setVisible(pane, false);

    m_title.reset();
    m_title.animate(m_leaving ? T::Anim_Out : T::Anim_In, frame);
    m_title.setText(T::T_Title_00, m_view.page == SettingsPage::Proxy ? stockText("Config_Proxy")
            : m_view.page == SettingsPage::Passwords                       ? stockText("Config_Password")
                                                                         : stockText("Config_Title"));

    if (m_view.page == SettingsPage::Proxy)
        poseProxy(frame);
    else if (m_view.page == SettingsPage::Passwords)
        posePasswords(frame);
    else
        poseMain(frame);
}

void SettingsScreen::poseFixed(Scene& scene, float frame)
{
    Fixed panes = fixedPanes(m_view.page);
    scene.reset();
    scene.setVisible(panes.column, false);
    if (Scene* bar = scene.part(panes.bar)) {
        bar->animate(panes.confirm >= 0 ? S::Anim__70 : S::Anim__0);
        bar->animate(m_leaving ? S::Anim_Out : S::Anim_In, frame);
        bar->setVisible(S::N_SlideButton, false);
    }
    m_thumb.reset();
    m_thumb.animate(m_leaving ? S::Anim_Out : S::Anim_In, frame);
    playPress(m_thumb, m_press, m_motion, m_view.pressed, SettingsItem::ScrollBar, m_now, S::Anim_Select, S::Anim_Unselect, -1);
    m_thumb.setVisible(S::N_Root, false);
    m_thumb.setVisible(S::N_ScrollBar, false);
    if (Scene* back = scene.part(panes.back)) {
        back->animate(m_leaving ? L::Anim_Out : L::Anim_In, frame);
        back->setText(L::T_BtnCorner, stockText("Config_ReturnBtn"));
        playPress(*back, m_press, m_motion, m_view.pressed, SettingsItem::Back, m_now, L::Anim_Select, L::Anim_Unselect, L::Anim_Decide);
    }
    if (panes.confirm < 0)
        return;
    if (Scene* next = scene.part(panes.confirm)) {
        next->animate(m_leaving ? R::Anim_Out : R::Anim_In, frame);
        next->setText(R::T_BtnCorner, stockText("Config_DecideBtn"));
        playPress(*next, m_press, m_motion, m_view.pressed, SettingsItem::Confirm, m_now, R::Anim_Select, R::Anim_Unselect, R::Anim_Decide);
    }
}

void SettingsScreen::poseMain(float frame)
{
    poseFixed(m_main, frame);
    Scene& scene = m_mainColumn;
    scene.reset();
    scene.animate(m_leaving ? C::Anim_Out : C::Anim_In, frame);
    scene.setVisible(C::L_BtnScrollBar, false);
    scene.setVisible(C::L_BtnCornerLB, false);

    scene.setText(C::T_Se, stockText("Config_Engine"));
    scene.setText(C::T_Notification, "");
    // The current engine checked, the other not, neither before one is picked. L_Google's logo is
    // swapped in at emit(), since no material names it; L_Yahoo takes the US one.
    // A check coming on plays CheckOn's 8 frames from when the engine was picked, then holds.
    float checkFrame = m_checkMoving ? framesSince(m_checkAt, m_now) : kCheckFrames;
    if (Scene* google = scene.part(C::L_Google)) {
        if (m_view.engine == SearchEngine::Google)
            google->animate(K::Anim_CheckOn, checkFrame);
        else
            google->animate(K::Anim_CheckOff);
    }
    if (Scene* yahoo = scene.part(C::L_Yahoo)) {
        if (m_view.engine == SearchEngine::Yahoo)
            yahoo->animate(K::Anim_CheckOn, checkFrame);
        else
            yahoo->animate(K::Anim_CheckOff);
        yahoo->animate(K::Anim_Logo, 1);
    }
    struct Label {
        int pane;
        const char* label;
    };
    for (Label label : { Label { C::L_BtnCookie, "Config_CookieDelete" }, Label { C::L_BtnPassword, "Config_Password" },
             Label { C::L_BtnSaveData, "Config_SaveDataInitialize" }, Label { C::L_BtnProxy, "Config_Proxy" },
             Label { C::L_BtnUserAgent, "Config_UserAgent" }, Label { C::L_BtnWebInspector, "Config_WebInspector_ToEnable" } }) {
        if (Scene* button = scene.part(label.pane)) {
            const std::string text = stockText(label.label);
            button->setText(B::T_BtnBasic_00, text);
            button->setTextSize(B::T_BtnBasic_00, 1);
            // A label wider than the button's text box shrinks to fit it, so neither end is cut off.
            float wide = button->textWidth(B::T_BtnBasic_00, text);
            float box = button->width(B::T_BtnBasic_00);
            button->setTextSize(B::T_BtnBasic_00, wide > box ? box / wide : 1);
        }
    }
    scene.setText(C::T_NoButton,
        stockText("Config_InfomationTvArea"));
    scene.setText(C::T_UserAgent, m_view.userAgentName.empty() ? ownText("Own_UserAgent_Default") : m_view.userAgentName);
    scene.setText(C::T_WebInspector, "");
    scene.setText(C::T_VerInfoTitle, stockText("Config_Version"));
    fitText(scene, C::kLayout, C::T_VerInfo, m_view.version, false);
    for (const Row& row : kMainRows) {
        // Developer Tools does nothing here yet, and User Names and Passwords nothing when it's
        // switched off, so they show as the console browser shows a button it's turned off.
        bool enabled = row.item != SettingsItem::DeveloperTools && (row.item != SettingsItem::Passwords || m_view.loginsOn);
        poseRow(scene, row, enabled, m_view.pressed, m_press, m_motion, m_now);
    }
    poseAdBlock(frame);
}

void SettingsScreen::poseAdBlock(float frame)
{
    auto fit = [](Scene& scene, int pane, const std::string& text) { fitText(scene, P::kLayout, pane, text, pane == P::T_Caution); };
    // A check is on or off, and grayed when its row can't be used.
    auto check = [](Scene& scene, bool checked, bool enabled) {
        if (Scene* box = scene.part(P::L_CheckSavePassword))
            box->animate(!enabled ? (checked ? W::Anim_CheckInvalid : W::Anim_CheckOff) : checked ? W::Anim_CheckOn : W::Anim_CheckOff);
    };
    for (Scene* scene : { &m_adBlock, &m_trackers }) {
        scene->reset();
        scene->animate(m_leaving ? P::Anim_Out : P::Anim_In, frame);
        for (int pane : { P::L_BtnScrollBar, P::L_BtnCornerLB, P::L_BtnCornerRB })
            scene->setVisible(pane, false);
    }

    fit(m_adBlock, P::T_SavePassword, ownText("Own_Config_BlockAds"));
    fit(m_adBlock, P::T_Caution, m_view.blockAdsNote);
    check(m_adBlock, m_view.blockAds, m_view.blockAdsUsable);
    poseRow(m_adBlock, { P::L_CheckSavePassword, Kind::Box, SettingsItem::BlockAds }, m_view.blockAdsUsable, m_view.pressed, m_press, m_motion,
        m_now);
    if (Scene* button = m_adBlock.part(P::L_BtnDeletePassword)) {
        const std::string label = ownText("Own_Config_UpdateListBtn");
        button->setText(B::T_BtnBasic_00, label);
        button->setTextSize(B::T_BtnBasic_00, 1);
    }
    poseRow(m_adBlock, { P::L_BtnDeletePassword, Kind::Basic, SettingsItem::UpdateAdList }, m_view.updateListUsable, m_view.pressed, m_press,
        m_motion, m_now);

    m_trackers.setVisible(P::L_BtnDeletePassword, false);
    fit(m_trackers, P::T_SavePassword, ownText("Own_Config_BlockTrackers"));
    fit(m_trackers, P::T_Caution, ownText(kAdListCredit));
    check(m_trackers, m_view.blockTrackers, m_view.blockTrackersUsable);
    poseRow(m_trackers, { P::L_CheckSavePassword, Kind::Box, SettingsItem::BlockTrackers }, m_view.blockTrackersUsable, m_view.pressed, m_press,
        m_motion, m_now);
}

void SettingsScreen::poseProxy(float frame)
{
    poseFixed(m_proxy, frame);
    Scene& scene = m_proxyColumn;
    scene.reset();
    scene.animate(m_leaving ? X::Anim_Out : X::Anim_In, frame);
    scene.setVisible(X::L_BtnScrollBar, false);
    scene.setVisible(X::L_BtnCornerLB, false);
    scene.setVisible(X::L_BtnCornerRB, false);

    scene.setText(X::T_Proxy, stockText("Config_Proxy_UseProxy"));
    scene.setText(X::T_Server, stockText("Config_Proxy_Server"));
    scene.setText(X::T_Port, stockText("Config_Proxy_Port"));
    scene.setText(X::T_AutoLogin, stockText("Config_Proxy_UseAutoAuthentication"));
    scene.setText(X::T_UserName, stockText("Config_Proxy_UserName"));
    scene.setText(X::T_Password, stockText("Config_Proxy_Password"));
    bool authentication = m_view.useProxy && m_view.useProxyAuthentication;
    // A box is checked or not, and when its row is off, its check shows grayed.
    auto check = [&](int pane, bool checked, bool enabled) {
        Scene* box = scene.part(pane);
        if (!box)
            return;
        if (!enabled)
            box->animate(checked ? W::Anim_CheckInvalid : W::Anim_CheckOff);
        else
            box->animate(checked ? W::Anim_CheckOn : W::Anim_CheckOff);
    };
    check(X::L_CheckProxy, m_view.useProxy, true);
    check(X::L_CheckAutoLogin, m_view.useProxyAuthentication, m_view.useProxy);
    auto field = [&](int pane, const std::string& text) {
        if (Scene* box = scene.part(pane))
            box->setText(F::T_TWindow, cutText(F::kLayout, F::T_TWindow, text, box->width(F::T_TWindow)));
    };
    field(X::L_TWdwServer, m_view.proxyServer);
    field(X::L_TWdwPort, m_view.proxyPort);
    field(X::L_TWdwUserName, m_view.proxyUser);
    field(X::L_TWdwPassWord, dots(m_view.proxyPassword));
    for (const Row& row : kProxyRows) {
        bool enabled = row.item == SettingsItem::UseProxy ? true
            : row.item == SettingsItem::ProxyUser || row.item == SettingsItem::ProxyPassword ? authentication
            : m_view.useProxy;
        poseRow(scene, row, enabled, m_view.pressed, m_press, m_motion, m_now);
    }
}

void SettingsScreen::posePasswords(float frame)
{
    poseFixed(m_passwords, frame);
    Scene& scene = m_passwordsColumn;
    scene.reset();
    scene.animate(m_leaving ? P::Anim_Out : P::Anim_In, frame);
    scene.setVisible(P::L_BtnScrollBar, false);
    scene.setVisible(P::L_BtnCornerLB, false);
    scene.setVisible(P::L_BtnCornerRB, false);

    // The check's label and the note are wider than their boxes in the Mac's font.
    fitText(scene, P::kLayout, P::T_SavePassword, stockText("Config_Password_Save"), false);
    fitText(scene, P::kLayout, P::T_Caution, stockText("Config_Password_Caution"), true);
    if (Scene* box = scene.part(P::L_CheckSavePassword))
        box->animate(m_view.saveLogins ? W::Anim_CheckOn : W::Anim_CheckOff);
    if (Scene* button = scene.part(P::L_BtnDeletePassword)) {
        const std::string label = stockText("Config_Password_DeleteBtn");
        button->setText(B::T_BtnBasic_00, label);
        // Measured at full size, since a part keeps the size the last pose gave it.
        button->setTextSize(B::T_BtnBasic_00, 1);
        float wide = button->textWidth(B::T_BtnBasic_00, label);
        float box = button->width(B::T_BtnBasic_00);
        button->setTextSize(B::T_BtnBasic_00, wide > box ? box / wide : 1);
    }
    for (const Row& row : kPasswordRows)
        poseRow(scene, row, true, m_view.pressed, m_press, m_motion, m_now);
}

void SettingsScreen::addArea(Scene& scene, int part, int bounds, float originY, SettingsItem item)
{
    Scene* inner = scene.part(part);
    if (!inner)
        return;
    PanePoint at = scene.origin(part, kRootX, originY);
    // paneRect places a part's panes at scale 1, so its rect is scaled about the part's root for
    // the part's magnify.
    PaneRect rect = inner->paneRect(bounds, at.x, at.y);
    float left = at.x + (rect.x - at.x) * at.scaleX;
    float top = at.y + (rect.y - at.y) * at.scaleY;
    m_areas.push_back({ { static_cast<int>(std::lround(left)), static_cast<int>(std::lround(top)),
                            static_cast<int>(std::lround(rect.width * at.scaleX)), static_cast<int>(std::lround(rect.height * at.scaleY)) },
        item });
}

void SettingsScreen::makeAreas()
{
    Fixed panes = fixedPanes(m_view.page);
    Scene& page = fixed();
    // The title's banner is in front of the column, so a touch on it goes nowhere.
    m_areas.push_back({ m_title.paneRect(T::B_Title_00, kRootX, kRootY), SettingsItem::None });
    addArea(page, panes.back, L::B_BtnCorner_00, kRootY, SettingsItem::Back);
    addArea(page, panes.back, L::B_BtnCorner_01, kRootY, SettingsItem::Back);
    if (panes.confirm >= 0) {
        addArea(page, panes.confirm, R::B_BtnCorner_00, kRootY, SettingsItem::Confirm);
        addArea(page, panes.confirm, R::B_BtnCorner_01, kRootY, SettingsItem::Confirm);
    }
    // The bar, end to end and as wide as the thumb's touch box, which the column's own area stops
    // short of.
    float barEnd = panes.confirm >= 0 ? kProxyBarEnd : kMainBarEnd;
    const auto& box = S::kLayout.panes[S::B_SlideButton];
    PanePoint bar = page.origin(panes.bar, kRootX, kRootY);
    m_areas.push_back({ { static_cast<int>(std::lround(bar.x + box.x - box.width / 2)), static_cast<int>(std::lround(bar.y - barEnd)),
                            static_cast<int>(box.width), static_cast<int>(2 * barEnd) },
        SettingsItem::ScrollBar });
    float y = columnY();
    if (m_view.page == SettingsPage::Proxy) {
        for (const Row& row : kProxyRows)
            addArea(m_proxyColumn, row.pane, boundsOf(row.kind), y, row.item);
    } else if (m_view.page == SettingsPage::Passwords) {
        for (const Row& row : kPasswordRows)
            addArea(m_passwordsColumn, row.pane, boundsOf(row.kind), y, row.item);
    } else {
        float cut = groupCutY();
        for (const Row& row : kMainRows) {
            addArea(m_mainColumn, row.pane, boundsOf(row.kind), y, row.item);
            // What's under the Ad Blocking group draws lower by its height, and so is touched lower.
            if (m_areas.back().item == row.item && m_areas.back().rect.y >= cut)
                m_areas.back().rect.y += static_cast<int>(std::lround(m_groupHeight));
        }
        addArea(m_adBlock, P::L_CheckSavePassword, W::B_WdwCheck, adBlockY(), SettingsItem::BlockAds);
        addArea(m_adBlock, P::L_BtnDeletePassword, B::B_Btn_00, adBlockY(), SettingsItem::UpdateAdList);
        addArea(m_trackers, P::L_CheckSavePassword, W::B_WdwCheck, trackersY(), SettingsItem::BlockTrackers);
    }
    m_areas.push_back({ page.paneRect(panes.scrollArea, kRootX, kRootY), SettingsItem::ScrollArea });
}

void SettingsScreen::emit(std::vector<Quad>& quads)
{
    if (m_view.page == SettingsPage::None)
        return;
    bool main = m_view.page == SettingsPage::Main;
    Scene::TextHold hold(m_frame < kInFrames);
    m_backdrop.emit(quads, kRootX, kRootY);
    Scene& page = fixed();
    page.emit(quads, kRootX, kRootY);

    // The thumb runs from the bar's top end to its bottom one, its touch box meeting each end.
    float barEnd = main ? kMainBarEnd : kProxyBarEnd;
    const auto& box = S::kLayout.panes[S::B_SlideButton];
    float first = -barEnd + box.height / 2 - box.y;
    float last = barEnd - box.height / 2 - box.y;
    float travel = maxScroll() > 0 ? std::clamp(m_view.scroll / maxScroll(), 0.0f, 1.0f) : 0;
    PanePoint bar = page.origin(fixedPanes(m_view.page).bar, kRootX, kRootY);
    m_thumb.emit(quads, bar.x, bar.y + first + (last - first) * travel);

    size_t columnStart = quads.size();
    column().emit(quads, kRootX, columnY());
    if (main) {
        // Version Information and anything else under the group's place move down to make room.
        float cut = groupCutY() - 0.5f;
        for (size_t at = columnStart; at < quads.size(); ++at) {
            Quad& quad = quads[at];
            if (std::min(std::min(quad.y[0], quad.y[1]), std::min(quad.y[2], quad.y[3])) < cut)
                continue;
            for (float& y : quad.y)
                y += m_groupHeight;
        }
    }
    if (main) {
        // L_Google draws before L_Yahoo, so its logo is the first quad with the logo's material.
        const browser_ui::Material* logo = &K::kLayout.materials[K::Mat_P_YahooJapan];
        for (size_t at = columnStart; at < quads.size(); ++at) {
            if (quads[at].material == logo) {
                quads[at].texture = browser_ui::Tex_Config_googleS_q;
                quads[at].image = nullptr;
                break;
            }
        }
    }
    if (main) {
        m_adBlock.emit(quads, kRootX, adBlockY());
        m_trackers.emit(quads, kRootX, trackersY());
    }
    m_title.emit(quads, kRootX, kRootY);
}

float SettingsScreen::windowTop() const
{
    return m_view.page == SettingsPage::Main ? kRootY + kMainColumnY : kProxyWindowTop;
}

float SettingsScreen::windowBottom() const
{
    return windowTop() + kViewport;
}

bool SettingsScreen::itemRect(SettingsItem item, PaneRect& rect) const
{
    for (const Area& area : m_areas) {
        if (area.item == item) {
            rect = area.rect;
            return true;
        }
    }
    return false;
}

SettingsItem SettingsScreen::hit(int x, int y) const
{
    for (const Area& area : m_areas) {
        if (area.rect.contains(x, y))
            return area.item;
    }
    return SettingsItem::None;
}

} // namespace BiscottiWeb
