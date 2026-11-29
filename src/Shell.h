// The browser's own parts over the page: on the GamePad the top bar with its address field and
// corner buttons, the toolbar along the bottom, the balloon of tabs above it, and the dialogs and
// lists that come up in the middle; on the TV the load's bar and a notice board. The bars, the
// balloon and the TV's parts are the console browser's own layouts, posed with Scene and drawn on
// the GPU as quads. The dialogs and lists are drawn with Cairo into the GamePad's overlay, which
// goes over the quads. Only the parts whose state changed get drawn again. Everything here runs on
// the thread that drives the page.

#pragma once

#include "BookmarkScreen.h"
#include "DialogForm.h"
#include "DialogMotion.h"
#include "SearchSuggest.h"
#include "MiiMotion.h"
#include "Dropdown.h"
#include "FieldCaret.h"
#include "HistoryScreen.h"
#include "SettingsScreen.h"
#include "StateMotion.h"
#include "Scene.h"
#include "SceneQuads.h"
#include "Screen.h"
#include "TvCurtain.h"
#include "BiscottiBrowsing.h"

#include <cairo.h>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace BiscottiWeb {

// The GamePad's layout, in its 854x480 pixels: the rows the top bar and the toolbar take. Dialogs
// and lists go over the middle of the whole screen.
constexpr int kGamePadWidth = 854;
constexpr int kGamePadHeight = 480;
constexpr int kTopBarHeight = 32;
constexpr int kToolbarHeight = 50;

// How many rows of a list show at once, and how far apart they are.
constexpr int kListRows = 5;
constexpr int kListRowHeight = 70;

// A page's icon, 32-bit ARGB, width * 4 bytes a row.
struct TabIcon {
    std::vector<uint32_t> pixels;
    int width { 0 };
    int height { 0 };
};

// A tab as the strip shows it.
struct TabInfo {
    std::string title;
    bool loading { false };
    // 0 to 1 while loading.
    double progress { 0 };
    // Null until the page has one. A new icon comes as a new pointer.
    std::shared_ptr<const TabIcon> icon;

    bool operator==(const TabInfo&) const = default;
};

// A page's icon, premultiplied ARGB, as the RGBA a scene draws: kept premultiplied after
// setPremultipliedIcons(true), straight before.
Image iconImage(const TabIcon&);
void setPremultipliedIcons(bool);

enum class Target {
    None,
    Close,
    Settings,
    StartPage,
    PageInfo,
    Address,
    StopReload,
    Bookmarks,
    Back,
    Forward,
    ZoomOut,
    ZoomIn,
    Tabs,
    Search,
    Page,
    // On the strip of tabs: a tab by index, the close button on the one showing, and a new tab.
    StripTab,
    StripClose,
    StripAdd,
    // With a dialog or a list up: one of its buttons or rows, by index, or somewhere else.
    DialogButton,
    // DSelectEngine's logos, by index: 0 for Google, 1 for Yahoo!.
    DialogChoice,
    DialogField,
    // The scrolling rows of a page information or certificate dialog.
    DialogRows,
    ListRow,
    Outside,
    // With the bookmark book up: what's on it, with the slot for a bookmark.
    Book,
    // With settings up: what's on the page.
    Setting,
    // With the history list up: what's on it, with the row for a page.
    History,
};

struct Hit {
    Target target { Target::None };
    int index { -1 };
    BookItem book { BookItem::None };
    SettingsItem setting { SettingsItem::None };
    HistoryItem history { HistoryItem::None };
    int historyRow { -1 };
};

// Everything the shell shows. The browser keeps one and hands it to Shell::draw after each change.
struct ShellState {
    // The page's address, empty on the start page, and its title and icon, null for none.
    std::string address;
    std::string title;
    std::shared_ptr<const TabIcon> icon;
    bool loading { false };
    // 0 to 1 while loading.
    double progress { 0 };
    Biscotti::Security security { Biscotti::Security::None };
    bool canGoBack { false };
    bool canGoForward { false };
    bool canZoomOut { false };
    bool canZoomIn { true };
    // The bar button a touch is holding down, which shows pressed.
    Target pressed { Target::None };
    // While the address is typed with the keys alone, the address field shows addressTyped with the
    // caret after it, blinking from addressMovedAt, the time of the last change.
    bool addressEditing { false };
    std::string addressTyped;
    double addressMovedAt { 0 };
    // The bar button a touch last used, and when, in milliseconds on the clock draw() is given. A
    // button used goes on from Select to Decide, one let go unused to Unselect.
    Target decided { Target::None };
    double decidedAt { 0 };
    // The toolbar button a GamePad button last pressed, and when. keyedInvalid is set when the
    // button couldn't be used, which flashes it instead of pressing it.
    Target keyed { Target::None };
    double keyedAt { 0 };
    bool keyedInvalid { false };

    // A question in the middle of the GamePad, with one or two buttons, the last one the default,
    // and a title for the strip over it, empty for none. Empty for none.
    std::string dialog;
    std::vector<std::string> dialogButtons;
    std::string dialogTitle;
    // A big green check over the text, for a question that confirms a change.
    bool dialogCheck { false };
    // The cursor around the last button shows after a button was pressed and goes with a touch.
    bool dialogCursor { true };
    // The dialog button a touch is holding down, which shows pressed. -1 for none.
    int dialogPressed { -1 };
    // The text in a field under the question, for a page's prompt(). None for no field.
    std::optional<std::string> dialogField;
    // Where the D-pad's cursor is in a prompt, as moveFormCursor counts with one field: 0 the field, 1
    // Cancel, 2 OK. -1 for a dialog with no field.
    int promptCursor { -1 };
    // How far a prompt's question and field are scrolled up in their box, in pixels.
    int promptScroll { 0 };
    // Labeled fields or headed rows under the question, for the sign-in, page information and
    // certificate dialogs. Empty for none.
    DialogForm form;
    // The button the last question was answered with, the last one going out the way a yes does.
    int dialogAnswer { -1 };

    // A <select> list in the middle of the GamePad: its items, the one chosen before it opened, the
    // highlighted one and the first row shown. Empty for none.
    std::vector<Biscotti::PopupItem> list;
    int listChosen { -1 };
    int listHighlight { -1 };
    int listTop { 0 };
    // Whether the list last went away with a pick, which it goes out as.
    bool listPicked { false };
    // The row of the list a touch is holding down, and whether it's holding the thumb, which show pressed.
    int listPressed { -1 };
    bool listThumb { false };

    // WordSearch over the top of the GamePad while a search is typed. Not up for none.
    SearchBandState search;

    // AppliTitle's line over the toolbar's search button, ToolBar_Balloon_SearchGameTitle with the
    // suspended software's name in it. Empty for none.
    std::string balloon;

    // A line the TV shows over the page, empty for none.
    std::string tvNotice;
    // Whether the TV's curtain is closed.
    bool curtain { false };
    // When the curtain's flourish began, in milliseconds on the clock draw() is given, -1 for none.
    double curtainShowAt { -1 };
    // When X came up and the show's hit played, -1 while it's still down.
    double curtainShowReleasedAt { -1 };
    // The curtain is closed from the start, so the drapes are drawn at rest, not sliding in. Set until
    // the first change of the curtain.
    bool curtainAtRest { false };

    // The bookmark book, which takes the GamePad's toolbar's place while it's up.
    BookState book;

    // Settings, which cover the GamePad while a page of them is up.
    SettingsView settings;

    // The history list, which covers the GamePad while it's up.
    HistoryView history;

    // The open tabs in order, the one showing, whether the strip of them is up, and whether it
    // takes another.
    std::vector<TabInfo> tabs;
    int currentTab { 0 };
    bool tabStrip { false };
    // The toolbar slid off the bottom. The page keeps its size.
    bool toolbarHidden { false };
    bool canAddTab { true };
    // The only tab has an X, which goes back to the start page.
    bool canCloseLast { false };

    // Goes up each time what the page's overlay or the player draws changes.
    uint32_t pageOverlay { 0 };

    // The full-screen video player: the picture on both screens with the bar alone over it on the
    // GamePad, or on the TV alone with the page and the bar at the top on the GamePad.
    enum class Player {
        None,
        Both,
        TvOnly,
    };
    Player player { Player::None };
    // The image viewer covers the GamePad, so nothing of the shell's shows under its bar.
    bool viewer { false };
    // The manual is up with its own toolbar, which the browser draws in this one's place.
    bool manual { false };
};

// Where the shell's quads go: the screen's layer over the page, or a stand-in.
class ChromeLayer {
public:
    virtual ~ChromeLayer() = default;
    // The quads to draw over the page on a screen, in order, from the next frame on. The images
    // they point at are read before this returns.
    virtual void show(bool tv, const std::vector<Quad>&) = 0;
};

class Shell {
public:
    // tvWidth and tvHeight are the TV's size, the page's.
    Shell(Present::Screen&, ChromeLayer&, int tvWidth, int tvHeight);
    ~Shell();

    Shell(const Shell&) = delete;
    Shell& operator=(const Shell&) = delete;

    // now is in milliseconds, for the animations the state starts.
    void draw(const ShellState&, double now);
    // Off, dialogs come and go without moving. BISCOTTI_WEB_DIALOG_MOTION.
    void setDialogMotion(bool on) { m_dialogMotion.setOn(on); }
    // Off, bar buttons, the tab strip and the TV's bar and board snap to their states.
    void setStateMotion(bool on)
    {
        m_motionOn = on;
        m_book.setStateMotion(on);
        m_settings.setStateMotion(on);
        m_history.setStateMotion(on);
    }
    // The top bar's four corner buttons take a touch down to kTopBarTouchHeight, not kTopBarHeight. Off, only the bar's own
    // 32 pixels do. BISCOTTI_WEB_TOP_BAR_HIT.
    void setTopBarReach(bool on) { m_topBarReach = on; }
    // Off, the toolbar and top bar are emitted afresh each time the layer is built. BISCOTTI_WEB_DRAW_CACHE.
    void setDrawCache(bool on)
    {
        m_toolbarQuads.setKept(on);
        m_topBarQuads.setKept(on);
    }
    // How many times the toolbar's and the top bar's quads have been built.
    unsigned long toolbarBuilds() const { return m_toolbarQuads.builds(); }
    unsigned long topBarBuilds() const { return m_topBarQuads.builds(); }
    void setBookMarks(bool on) { m_book.setMarks(on); }
    // The page of the open book a point is over, for a swipe.
    BookTurn::Side bookSide(int x, int y) const { return m_book.slideSide(x, y); }
    // Whether a dialog is still coming up, and takes no input yet.
    bool dialogOpening(double now) const { return m_dialogMotion.opening(now); }
    // Whether an animation is still going, so the next draw moves it on even with the state as it
    // was.
    bool animating() const;
    // The toolbar's Mii sways while it shows, and hops from now when the bookmarks button is let go.
    void setMiiSway(bool sway) { m_miiSway = sway; }
    void hopMii(double now) { m_miiTapped = now; }
    // The Mii carries between the toolbar and the book with the stock clips and repeats while the book
    // is open, instead of cutting. openMiiBook and closeMiiBook start the clips.
    void setMiiMotion(bool motion) { m_miiMotion = motion; }
    void openMiiBook(double now, bool longWay) { m_miiMove.open(now, longWay); }
    void closeMiiBook(double now) { m_miiMove.close(now); }
    // Whether the Mii's move to the book or back is still going at now.
    bool miiMoveGoing(double now) const { return m_miiMotion && m_miiMove.moving(now); }
    // The 3D Mii's picture in place of the 2D Mii on the toolbar and in the book, from the next
    // draw on. A texture of -1 goes back to the 2D Mii. shown hears each time the picture comes
    // onto the GamePad or goes off it.
    void setMiiFigure(const MiiFigureQuad&, std::function<void(bool)> shown);

    // What a GamePad touch at x, y lands on. A dialog or a list that's up takes every touch.
    Hit hit(int x, int y) const;
    // How far the dialog's rows, or a prompt's question and field, as last drawn scroll, in pixels.
    int formMaxScroll() const { return m_formMaxScroll; }
    // How far the settings page as last drawn scrolls, and how far its scroll bar's thumb moves.
    float settingsScroll() const { return m_settings.maxScroll(); }
    float settingsBarTravel() const { return m_settings.barTravel(); }
    // Where the settings page as last drawn has an item. False for one it doesn't show.
    bool settingsItemRect(SettingsItem item, PaneRect& rect) const { return m_settings.itemRect(item, rect); }
    // The rows the settings column shows between.
    float settingsWindowTop() const { return m_settings.windowTop(); }
    float settingsWindowBottom() const { return m_settings.windowBottom(); }
    // The same for the history list.
    float historyScroll() const { return m_history.maxScroll(); }
    float historyBarTravel() const { return m_history.barTravel(); }

    // What goes over the page under everything of the shell's on a screen, asked for again when
    // ShellState's pageOverlay changes.
    using PageOverlay = std::function<void(bool tv, std::vector<Quad>&)>;
    void setPageOverlay(PageOverlay overlay) { m_pageOverlay = std::move(overlay); }
    // The console user's Mii, on the toolbar's bookmarks button and at the book's bottom left, null
    // for none. Set before the first draw, and it has to stay while the shell draws.
    void setMii(const Image*);
    // The Mii holds a book in this favorite color, 0 to 11: closed on the toolbar, open in the book. Not
    // called for none. The 3D Mii has its own, so this is for the 2D one.
    void setMiiBook(int favoriteColor);
    // What the full-screen player draws on a screen while ShellState's player says it's up: over
    // the picture on the TV, and on the GamePad over the picture or over everything of the shell's.
    void setPlayer(PageOverlay player) { m_player = std::move(player); }
    // What goes over everything on the TV, the curtain too, asked for again when ShellState's
    // pageOverlay changes.
    using TvCover = std::function<void(std::vector<Quad>&)>;
    void setTvCover(TvCover cover) { m_tvCover = std::move(cover); }
    // A list drawn from the console browser's DropdownList, not Biscotti Web's own.
    // BISCOTTI_WEB_DROPDOWN.
    void setStockDropdown(bool);
    // What goes over everything on the GamePad, the long-press menu and the image viewer's bar,
    // asked for again when ShellState's pageOverlay changes.
    void setGamePadCover(TvCover cover) { m_gamePadCover = std::move(cover); }

private:
    struct Box {
        double x { 0 };
        double y { 0 };
        double width { 0 };
        double height { 0 };
        bool contains(double px, double py) const { return px >= x && px < x + width && py >= y && py < y + height; }
    };

    // Put each layout in the pose the state calls for.
    void poseTopBar(const ShellState&, float slideFrame);
    void emitAddressCaret(std::vector<Quad>&, const ShellState&, double now);
    void poseToolbar(const ShellState&);
    void poseStrip(const ShellState&);
    void poseTv(const ShellState&);
    // The animations of one button's Select, Unselect and Decide, and what it plays now.
    struct PressAnims {
        int select;
        int unselect;
        int decide;
        int keyDecide { -1 };
        int keyInvalid { -1 };
    };
    void playPress(Scene&, const ShellState&, Target, const PressAnims&, const std::vector<int>& panes, int decideSkips = -1);
    void drawMiddle(cairo_t*, const ShellState&, double now, bool newDialog);
    // How much of BtnDialog_00's Select, Unselect or Decide scale a dialog button has at now: 1 at rest.
    float dialogButtonScale(int index, const ShellState&);

    Present::Screen& m_screen;
    ChromeLayer& m_layer;
    int m_tvWidth;
    int m_tvHeight;
    cairo_surface_t* m_gamePad { nullptr };

    Scene m_topBar;
    FieldCaret m_caret;
    Scene m_toolbar;
    Scene m_balloon;
    Scene m_progress;
    Scene m_board;
    BookmarkScreen m_book;
    SettingsScreen m_settings;
    HistoryScreen m_history;
    // A BtnTab for each tab, made as tabs open.
    std::vector<std::unique_ptr<Scene>> m_tabs;
    // Where MainDrc and MainTv put them.
    PanePoint m_topBarAt;
    PanePoint m_toolbarAt;
    // The two scenes that stay put while the layer is built again for something moving.
    SceneQuads m_toolbarQuads;
    SceneQuads m_topBarQuads;
    // When the toolbar last started sliding, and the frame of that slide the last draw posed.
    double m_toolbarSince { 0 };
    float m_toolbarFrame { 0 };
    bool m_toolbarSliding { false };
    // The stock state animations: what each button plays, the tab strip's and its mark's coming and
    // going, and the TV bar's and board's. m_now is the draw's time for the pose functions.
    bool m_motionOn { true };
    bool m_topBarReach { true };
    double m_now { 0 };
    PressMotion m_press;
    // The dialog's buttons are drawn with cairo, so BtnDialog_00 is posed here for the scale it gives
    // each one, and m_dialogPress keeps their Select and Unselect.
    Scene m_dialogButton;
    PressMotion m_dialogPress;
    bool m_dialogPressMoving { false };
    bool m_dialogPressMoved { false };
    PresenceMotion m_stripMotion;
    PresenceMotion m_tipsMotion;
    PresenceMotion m_barMotion;
    PresenceMotion m_boardMotion;
    // Whether the strip came up from a touch on the tab button, which its mark follows over
    // TabOpenDecide.
    bool m_tipsDecided { false };
    bool m_padMoved { false };
    bool m_stripMoved { false };
    bool m_tvMoved { false };
    bool m_padMoving { false };
    bool m_stripMoving { false };
    bool m_tvMoving { false };
    // The load bar's progress and the board's line as last shown, which they keep while they go out.
    double m_barProgress { 0 };
    std::string m_barTitle;
    std::string m_boardLine;
    PanePoint m_balloonAt;
    PanePoint m_progressAt;
    // The page's icon as the top bar draws it, and each tab's as the strip does, with the icons
    // they were made from.
    Image m_favicon;
    std::shared_ptr<const TabIcon> m_faviconFrom;
    std::vector<Image> m_tabIcons;
    std::vector<std::shared_ptr<const TabIcon>> m_tabIconsFrom;
    const Image* m_mii { nullptr };
    std::optional<MiiBookStyle> m_miiBook;
    bool m_miiSway { false };
    bool m_miiMotion { false };
    MiiTransition m_miiMove;
    double m_miiTapped { 0 };
    MiiFigureQuad m_figure;
    std::function<void(bool)> m_figureShown;
    bool m_figureOn { false };
    bool m_figureChanged { false };
    bool sliding() const;
    bool miiMoving() const;

    // What was drawn last, to tell what changed, and whether anything has been drawn yet.
    ShellState m_drawn;
    bool m_drawnOnce { false };
    PageOverlay m_pageOverlay;
    PageOverlay m_player;
    TvCover m_tvCover;
    TvCover m_gamePadCover;
    std::unique_ptr<Dropdown> m_dropdown;
    bool m_dropdownMoving { false };
    // When the top bar's corner buttons last started sliding between the start page's pair and a
    // web page's, 0 for never, and the frame the slide is at as of the last draw.
    double m_slideStart { 0 };
    // The top bar's progress fill and stop or reload mark moving to where the load puts them, and the last
    // progress the fill showed, which it keeps while it fades out.
    LoadingMotion m_loading;
    double m_heldProgress { 0 };
    float m_slideFrame { 0 };

    // Where the last draw put the dialog's buttons, the list's rows and the strip's tabs and
    // buttons, for hit().
    std::vector<Box> m_dialogButtonBoxes;
    Box m_dialogBox;
    Box m_dialogFieldBox;
    std::vector<Box> m_formFieldBoxes;
    Box m_formRowsBox;
    int m_formMaxScroll { 0 };
    DialogMotion m_dialogMotion { kGamePadWidth, kGamePadHeight };
    TvCurtain m_curtain;
    Box m_listBox;
    Box m_listRowsBox;
    std::vector<PaneRect> m_stripTabRects;
    PaneRect m_stripCloseRect;
    PaneRect m_stripAddRect;
    PaneRect m_stripRect;
};

} // namespace BiscottiWeb
