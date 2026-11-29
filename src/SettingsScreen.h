// Settings on the GamePad, drawn from the console browser's own layouts: Config, the main page,
// ConfigProxy, the proxy page, and ConfigPassword, the saved logins page, each under Title_00, with
// a scroll bar on the right and Back in the corner, plus Confirm on the proxy and logins pages. Both go over MainDrc's backdrop, since their panels are
// black at a fifth of full alpha and their notes gray, which only read on the light ground the
// browser draws everywhere else.

#pragma once

#include "Scene.h"
#include "Settings.h"
#include "StateMotion.h"

#include <string>
#include <vector>

namespace BiscottiWeb {

enum class SettingsPage {
    None,
    Main,
    Proxy,
    Passwords,
};

// What a touch lands on while a page is up.
enum class SettingsItem {
    None,
    Back,
    Confirm,
    Google,
    Yahoo,
    Cookies,
    Passwords,
    Reset,
    Proxy,
    UserAgent,
    DeveloperTools,
    HelpEngine,
    HelpCookies,
    HelpPasswords,
    HelpReset,
    HelpProxy,
    HelpVersion,
    // Anywhere else in the column, which a drag scrolls.
    ScrollArea,
    // The scroll bar along the right, where a drag moves the thumb with the finger.
    ScrollBar,
    UseProxy,
    ProxyServer,
    ProxyPort,
    UseProxyAuthentication,
    ProxyUser,
    ProxyPassword,
    SaveLogins,
    DeleteLogins,
    BlockAds,
    UpdateAdList,
    BlockTrackers,
};

struct SettingsView {
    SettingsPage page { SettingsPage::None };
    SearchEngine engine { SearchEngine::Unset };
    // The Set User Agent choice's name, empty for Own_UserAgent_Default.
    std::string userAgentName;
    std::string version;
    bool useProxy { false };
    std::string proxyServer;
    std::string proxyPort;
    bool useProxyAuthentication { false };
    std::string proxyUser;
    // Drawn as a dot for each character.
    std::string proxyPassword;
    // User Names and Passwords opens its page; off, the row shows grayed.
    bool loginsOn { false };
    // The logins page's Save User Names and Passwords check.
    bool saveLogins { true };
    // The main page's Ad Blocking group: the Block Ads check and its status line, Update List, and
    // Also Block Trackers, each grayed when it can't be used.
    bool blockAds { false };
    bool blockAdsUsable { false };
    std::string blockAdsNote;
    bool updateListUsable { false };
    bool blockTrackers { false };
    bool blockTrackersUsable { false };
    // How far the column is scrolled, 0 to maxScroll().
    float scroll { 0 };
    // What a touch is holding down, which shows pressed.
    SettingsItem pressed { SettingsItem::None };
    // What a touch last used, and when, in milliseconds. A button used goes on from Select to
    // Decide, one let go unused to Unselect.
    SettingsItem decided { SettingsItem::None };
    double decidedAt { 0 };

    bool operator==(const SettingsView&) const = default;
};

// The main page's row an item sits on, for Left and Right: the two engines and their help share one, and
// each other help button shares its button's. 0 for one alone on its row.
inline int settingsRow(SettingsItem item)
{
    switch (item) {
    case SettingsItem::Google:
    case SettingsItem::Yahoo:
    case SettingsItem::HelpEngine:
        return 1;
    case SettingsItem::Cookies:
    case SettingsItem::HelpCookies:
        return 2;
    case SettingsItem::Passwords:
    case SettingsItem::HelpPasswords:
        return 3;
    case SettingsItem::Reset:
    case SettingsItem::HelpReset:
        return 4;
    case SettingsItem::Proxy:
    case SettingsItem::HelpProxy:
        return 5;
    default:
        return 0;
    }
}

class SettingsScreen {
public:
    // The Google logo, which no material names, for loading with the layouts' textures.
    static constexpr int kExtraTexture = browser_ui::Tex_Config_googleS_q;

    SettingsScreen();

    // Poses the page for the view; now is in milliseconds, for the page's way in, which starts when
    // the page changes.
    void pose(const SettingsView&, double now);
    bool animating() const;
    // True while a close plays its Out animations over the page it left, which still draws.
    bool leaving() const { return m_leaving; }
    // Off, a button held down holds Select and snaps back. BISCOTTI_WEB_STATE_MOTION.
    void setStateMotion(bool on) { m_motion = on; }
    // Adds the quads for the page as last posed, back to front, nothing for SettingsPage::None.
    void emit(std::vector<Quad>&);
    // What a GamePad touch lands on as last posed. Buttons that do nothing still say which they
    // are, and so do the proxy fields while they're shown off.
    SettingsItem hit(int x, int y) const;
    // Where an item is as last posed, the first area it has. False for one the page doesn't have.
    bool itemRect(SettingsItem, PaneRect&) const;
    // The screen rows the column shows between, under the title and above the footer, for the scroll that puts a button in view.
    float windowTop() const;
    float windowBottom() const;
    // How far the page as last posed scrolls, the column's height less the 368 pixels it shows.
    float maxScroll() const;
    // How far the thumb's middle moves from one end of the bar to the other, in GamePad pixels.
    float barTravel() const;

private:
    struct Area {
        PaneRect rect;
        SettingsItem item;
    };

    Scene& fixed();
    Scene& column();
    const Scene& column() const;
    float columnY() const;
    void posePage(float frame);
    void poseMain(float frame);
    void poseProxy(float frame);
    void posePasswords(float frame);
    void poseAdBlock(float frame);
    // Where the group starts on screen: the top of Version Information as the scroll puts it, which
    // moves down by m_groupHeight, along with what's under it.
    float groupCutY() const;
    // Where m_adBlock's and m_trackers' roots go.
    float adBlockY() const;
    float trackersY() const;
    // The scroll bar, the thumb and the corners, Confirm on the proxy and logins pages only.
    void poseFixed(Scene&, float frame);
    void addArea(Scene& scene, int part, int bounds, float originY, SettingsItem);
    void makeAreas();

    Scene m_backdrop;
    // Each page twice: once for what stays put, the scroll bar's track and the corners, and once for
    // the column alone, drawn lower or higher by the scroll, since a Scene moves a pane only along x.
    Scene m_main;
    Scene m_mainColumn;
    Scene m_proxy;
    Scene m_proxyColumn;
    Scene m_passwords;
    Scene m_passwordsColumn;
    // The Ad Blocking group between Enable Developer Tools and Version Information, two copies of
    // ConfigPassword: Block Ads with its status line and Update List, then Also Block Trackers with
    // the lists' credit. How far each one's top sits from its root, their heights, and how much the
    // group adds to the column.
    Scene m_adBlock;
    Scene m_trackers;
    float m_adBlockTop { 0 };
    float m_adBlockHeight { 0 };
    float m_trackersTop { 0 };
    float m_groupHeight { 0 };
    Scene m_title;
    // The scroll bar's thumb on its own, for the same reason.
    Scene m_thumb;
    SettingsView m_view;
    // What each button plays for the state its touch is in, keyed by SettingsItem, and the time of
    // the last pose for the functions that pose them.
    PressMotion m_press;
    bool m_motion { true };
    bool m_pressMoving { false };
    double m_decidedSeen { 0 };
    double m_now { 0 };
    double m_start { 0 };
    float m_frame { -1 };
    bool m_leaving { false };
    // When the engine was last picked on the page showing, and whether its check is still coming on.
    double m_checkAt { 0 };
    bool m_checkMoving { false };
    double m_leaveStart { 0 };
    // Front to back, so the first that holds a touch wins.
    std::vector<Area> m_areas;
};

} // namespace BiscottiWeb
