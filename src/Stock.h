// More of the console browser's behavior, the parts that need nothing of the console: a held
// button's repeats, how many of a list's items show, the start page's favorite bookmarks, and the
// env.txt switches that turn each of the newer behaviors off.

#pragma once

#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

namespace BiscottiWeb {

// Each on unless env.txt sets its name to 0.
struct StockSwitches {
    // A held D-pad or left stick direction repeats. BISCOTTI_WEB_REPEAT.
    bool repeat { true };
    // Pages a tab keeps back and forward, 0 for the engine's own. BISCOTTI_WEB_HISTORY.
    int historyPages { 16 };
    // A list shows its first 500 items and says so, and one with nothing to pick says that
    // instead. BISCOTTI_WEB_OPTION_CAP.
    bool optionCap { true };
    // The start page lists the five bookmarks opened most. BISCOTTI_WEB_FAVORITES.
    bool favorites { true };
    // The book opens the long way when it's been 7 days. BISCOTTI_WEB_BOOK_FIRST.
    bool bookFirst { true };
    // A search with no engine picked asks for one first. BISCOTTI_WEB_ASK_ENGINE.
    bool askEngine { true };
    // The proxy page says when the system's own proxy is on. BISCOTTI_WEB_SYSTEM_PROXY.
    bool systemProxy { true };
    // The user agents carry the console's language and region, not en and US.
    // BISCOTTI_WEB_UA_LOCALE.
    bool userAgentLocale { true };
    // Requests and navigator.language carry the console's language and region. Off, the engine's default,
    // en-US. BISCOTTI_WEB_LANGUAGES.
    bool languages { true };
    // The load bars move in steps of 1%. BISCOTTI_WEB_PROGRESS_STEPS.
    bool progressSteps { true };
    // Dialogs grow in and shrink or swell out over a dim that fades. BISCOTTI_WEB_DIALOG_MOTION.
    bool dialogMotion { true };
    // Bar and toolbar buttons play Decide and Unselect as a touch ends, the tab strip and the TV's bar and board play In
    // and Out, and what repeats on them repeats. Off, they snap to the first state. BISCOTTI_WEB_STATE_MOTION.
    bool stateMotion { true };
    // The top bar's four corner buttons take a touch down to 46 pixels, not the bar's own 32. BISCOTTI_WEB_TOP_BAR_HIT.
    bool topBarHit { true };
    // The left stick scrolls Settings and History, the D-pad and A work Settings and the book, the stick and -/+ work the
    // image viewer, History's cursor starts at the first row showing, B in a player's list returns to its settings list
    // and B twice in the manual closes it. BISCOTTI_WEB_PAD_NAV.
    bool padNav { true };
    // Back from the proxy and logins pages returns Settings to where it was scrolled and asks before dropping what was
    // typed. BISCOTTI_WEB_SETTINGS_BACK.
    bool settingsBack { true };
    // The GamePad layer keeps the toolbar's and the top bar's quads between frames, and a scale animation keeps its
    // text images. Off, each frame builds and draws them again. BISCOTTI_WEB_DRAW_CACHE.
    bool drawCache { true };
    // The page fades out and back in around Back and Forward, and in on a tab switch, by the Desk
    // layout's tracks. BISCOTTI_WEB_PAGE_FADE.
    bool pageFade { true };
    // A page's prompt() asks in a dialog with a field, not straight on the keyboard. BISCOTTI_WEB_PROMPT.
    bool prompt { true };
    // X closes and opens a curtain over the TV. BISCOTTI_WEB_CURTAIN.
    bool curtain { true };
    // Holding X to open the curtain opens it with the spotlights, a drum roll and the stars. Needs
    // the curtain. BISCOTTI_WEB_CURTAIN_SHOW.
    bool curtainShow { true };
    // The curtain starts closed on every run. Off by default: the page is on the TV from the start and X closes the
    // curtain. It isn't kept in the save either way. Needs the curtain. BISCOTTI_WEB_TV_CURTAIN=1.
    bool tvCurtain { false };
    // The book opens where it was left, not at its first spread. BISCOTTI_WEB_BOOK_SPREAD.
    bool bookSpread { true };
    // Moving a bookmark marks the slot or gap it would go to. BISCOTTI_WEB_BOOK_MARKS.
    bool bookMarks { true };
    // A swipe along a page toward the spine turns it. BISCOTTI_WEB_BOOK_SWIPE.
    bool bookSwipe { true };
    // Pressing the left stick slides the toolbar away and back. BISCOTTI_WEB_STICK_TOOLBAR.
    bool stickToolbar { true };
    // Pressing the right stick zooms to the fit, or at the fit to the block in the middle.
    // BISCOTTI_WEB_STICK_ZOOM.
    bool stickZoom { true };
    // Only a tap or A on a page's text field brings the keyboard up, not the page focusing one by
    // itself, and a tap on the field that has focus brings it up too. BISCOTTI_WEB_FIELD_FOCUS.
    bool fieldFocus { true };
    // The D-pad moves a cursor over the sign-in dialog's fields and buttons, and A on a field brings
    // the keyboard up. Off, A always picks the right-hand button. BISCOTTI_WEB_FORM_CURSOR.
    bool formCursor { true };
    // The keyboard reads the GamePad on the frames' thread while the engine's thread hasn't fed
    // it for 100 ms. BISCOTTI_WEB_KEYBOARD_READS.
    bool keyboardReads { true };
    // A page field's keyboard has the word prediction row. BISCOTTI_WEB_PREDICT.
    bool predict { true };
    // What's typed in a page field's keyboard reaches the field as it's typed, so a page's own
    // suggestions show under it, and OK only sends Enter. BISCOTTI_WEB_LIVE_TYPING.
    bool liveTyping { true };
    // A page field's keyboard is only the keys at the bottom of the GamePad, with the page and its
    // suggestions showing above them, when the field gets its text as it's typed.
    // BISCOTTI_WEB_KEYBOARD_ONLY.
    bool keyboardOnly { true };
    // The page lifts on the GamePad so a field the keys alone would cover shows above them.
    // BISCOTTI_WEB_KEYBOARD_SCROLL.
    bool keyboardScroll { true };
    // The address is typed with the keys alone, the address field above them showing what's typed
    // with the stock caret. BISCOTTI_WEB_ADDRESS_KEYS.
    bool addressKeys { false };
    // The only tab has an X too, and closing it goes back to the start page, or does nothing there.
    // BISCOTTI_WEB_LONE_TAB_X.
    bool loneTabX { true };
    // A page's window.close() closes its tab, by the rules of the tab's X.
    // BISCOTTI_WEB_WINDOW_CLOSE.
    bool windowClose { true };
    // A page can open a window only for a tap or a key on the tab showing, and a tap at six tabs says
    // so instead of sending the page somewhere else. BISCOTTI_WEB_POPUP_RULES.
    bool popupRules { true };
    // A page with unsaved work asks "leave this site?" before a load, Back or the tab's X.
    // BISCOTTI_WEB_LEAVE_SITE.
    bool leaveSite { true };
    // The start page reloads for new icons once nothing is touching or up for 2 s.
    // BISCOTTI_WEB_ICON_RELOAD_WAIT.
    bool iconReloadWait { true };
    // The TV shows the touch mark where the finger is while a drag scrolls the page.
    // BISCOTTI_WEB_TOUCH_MARK.
    bool touchMark { true };
    // A drag that starts where the page takes the finger as the mouse (touch-action: none, as on a
    // map) goes to the page as mousedown, mousemove and mouseup, and doesn't scroll.
    // BISCOTTI_WEB_DRAG_PAGE.
    bool dragPage { true };
    // A single-line field's keys alone lift the page further, so a suggestion list under the field
    // shows above the keys. BISCOTTI_WEB_SUGGEST_ROOM.
    bool suggestRoom { true };
    // Site icons on the start page and in the book, fetched once and kept on the SD.
    // BISCOTTI_WEB_SITE_ICONS.
    bool siteIcons { true };
    // Button and page sounds. BISCOTTI_WEB_SOUNDS.
    bool sounds { true };
    // Each sound has zeros after it and fades out over its last few milliseconds, and a sound goes on
    // an idle voice first. BISCOTTI_WEB_SOUND_TAIL.
    bool soundTail { true };
    // The video player's buttons and knob make the bar's sounds. BISCOTTI_WEB_PLAYER_SOUNDS.
    bool playerSounds { true };
    // The toolbar's own tap sound, taps and slid-off presses on settings rows, dialog buttons and the
    // book, and the scroll bars' thumb, clicks and end stops. BISCOTTI_WEB_UI_SOUNDS_EXTRA.
    bool uiSoundsExtra { true };
    // An <audio controls> shows the inline bar, with play, the times and the timeline.
    // BISCOTTI_WEB_AUDIO_CONTROLS.
    bool audioControls { true };
    // A <video>'s showing subtitles and captions draw over its picture, and the full-screen player has
    // CC and Y for them. BISCOTTI_WEB_CAPTIONS.
    bool captions { true };
    // A <video> in the page shows the spinner at its middle while it waits for data, and plays Out
    // when the wait ends. BISCOTTI_WEB_INLINE_SPINNER.
    bool inlineSpinner { true };
    // The video player's settings button, in the inline bar and in the full-screen toolbar's
    // quality slot, with lists for captions, quality and speed. Off, the slot is the old HQ step up.
    // BISCOTTI_WEB_PLAYER_MENU.
    bool playerMenu { true };
    // The toolbar's Mii sways while it shows and hops when tapped. BISCOTTI_WEB_MII_SWAY.
    bool miiSway { true };
    // The Mii moves between the toolbar and the open book, and repeats while the book is open, where
    // off it cuts. BISCOTTI_WEB_MII_MOTION.
    bool miiMotion { true };
    // A server's or proxy's 401 or 407 asks for a user name and password in the console browser's
    // User Authentication dialog. BISCOTTI_WEB_AUTH_DIALOG.
    bool authDialog { true };
    // Page information and a certificate that doesn't check out show in the console browser's Page
    // Information and certificate error dialogs, with rows that scroll. BISCOTTI_WEB_INFO_DIALOGS.
    bool infoDialogs { true };
    // The reset confirmation draws as DFormat, a blue Reset over a dark Cancel, and the search engine
    // question as DSelectEngine, the Google and Yahoo! logos with a check on the pick.
    // BISCOTTI_WEB_STOCK_DIALOGS.
    bool stockDialogs { true };
    // The search typed on the keyboard shows WordSearch over the page with the engine's suggestions for the
    // text so far, which sends the text to Google or Yahoo! as it is typed, so it is off unless it is 1.
    // BISCOTTI_WEB_SEARCH_SUGGEST.
    bool searchSuggest { false };
    // An HTTP error answer with no body shows the console browser's error page, 112-1 and the
    // status. An answer with a body shows as the server sent it. BISCOTTI_WEB_HTTP_ERRORS.
    bool httpErrors { true };
    // A tap on the page puts the browser's touch ripple on both screens. BISCOTTI_WEB_RIPPLES.
    bool ripples { true };
    // A tap on one of the GamePad's own buttons puts the small ripple, TouchEffectSDrc, where it landed.
    // BISCOTTI_WEB_CONTROL_RIPPLES.
    bool controlRipples { true };
    // The browser's loading screen covers the TV from the start until the first page has loaded.
    // BISCOTTI_WEB_LOADING_SCREEN.
    bool loadingScreen { true };
    // A page's <select> opens the console browser's DropdownList, with its scroll bar and the
    // edges that scroll it. BISCOTTI_WEB_DROPDOWN.
    bool dropdown { true };
    // Holding still on a link, image or video brings up the console browser's long-press menu.
    // BISCOTTI_WEB_HOLD_MENU.
    bool holdMenu { true };
    // The long-press menu's Image Preview shows the image on its own with the viewer's toolbar.
    // BISCOTTI_WEB_IMAGE_VIEWER.
    bool imageViewer { true };
    // Image Preview's Display button puts the picture on the TV alone with the toolbar along the
    // GamePad's top, and back. Off, the button stays grayed out. BISCOTTI_WEB_IMAGE_DISPLAY.
    bool imageDisplay { true };
    // The D-pad's frame, NodeFrameFocused, goes around the link or field it lands on, on both
    // screens. BISCOTTI_WEB_FOCUS_FRAME.
    bool focusFrame { true };
    // The shade under the link a finger is on, NodeFrameMouse, on both screens. BISCOTTI_WEB_LINK_SHADE.
    bool linkShade { true };
    // The corner marks, SelectFrameDrc, around the control a finger is on, on the GamePad.
    // BISCOTTI_WEB_SELECT_FRAME.
    bool selectFrame { true };
    // The page's drop shadow, DropShadowDrc and DropShadowTv, along the edges a page that doesn't
    // fill its screen leaves. BISCOTTI_WEB_PAGE_SHADOW.
    bool pageShadow { true };
    // A double tap on the page zooms in on the block under it, and another zooms back.
    // BISCOTTI_WEB_DOUBLE_TAP.
    bool doubleTap { true };
    // Holding on text selects it, sliding takes in more, and Copy and Search come up along the
    // bottom. It needs the long press, so BISCOTTI_WEB_HOLD_MENU too. BISCOTTI_WEB_TEXT_SELECT.
    bool textSelect { true };
    // The tabs left open come back at the next start. BISCOTTI_WEB_RESTORE_TABS.
    bool restoreTabs { true };
    // A first start has Google, Nintendo and Yahoo! in the book. BISCOTTI_WEB_DEFAULT_BOOKMARKS.
    bool defaultBookmarks { true };
    // Holding B closes the tab showing, and tapping it goes back as the lift. BISCOTTI_WEB_HOLD_B.
    bool holdB { true };
    // ZL and ZR together start and end tilt scrolling with the GamePad, and without it they stay
    // with Find as before. Tilting does nothing until they're pressed. BISCOTTI_WEB_TILT_SCROLL.
    bool tiltScroll { true };
    // Tilt scrolling shows the stock marks: LoupeFrame and the rails, and the tipping GamePad on the TV
    // for its first seconds. BISCOTTI_WEB_LOUPE.
    bool loupe { true };
    // The Mii by the toolbar says a tip in MiiTipsDrc's balloon on each of the first 20 starts, and a
    // greeting for the time of day after. BISCOTTI_WEB_MII_TIPS.
    bool miiTips { true };
    // The start page's Manual button opens Biscotti Web's own manual page. BISCOTTI_WEB_MANUAL.
    bool manual { true };
    // While the manual is up, its own toolbar, contents and the TV's key guide take the browser toolbar's
    // place. BISCOTTI_WEB_MANUAL_CHROME.
    bool manualChrome { true };
    // A tab a page opens by itself shows the strip until a tap on the page, not for 2 s. BISCOTTI_WEB_STRIP_HOLD.
    bool stripHold { true };
    // A load that can't reach its host on a console with no connection says so in a dialog. BISCOTTI_WEB_NET_NOTICE.
    bool netNotice { true };
    // The browser's own text comes out in the console's language from the message packs. BISCOTTI_WEB_LOCAL_TEXT.
    bool localText { true };
    // The page showing hears the amiibo events from the NFC reader, read only. Off unless BISCOTTI_WEB_AMIIBO=1.
    bool amiibo { false };
    // A page's window hears WiiUForeground when the browser comes back from the HOME Menu. BISCOTTI_WEB_FOREGROUND_EVENT.
    bool foregroundEvent { true };
    // An exception out of the loop says the browser will now close before it does. BISCOTTI_WEB_FATAL_DIALOG.
    bool fatalDialog { true };
    // The HOME menu is refused while the loading screen is up, and a press of HOME shows the crossed-out
    // house. BISCOTTI_WEB_HOME_NIX.
    bool homeNix { true };
    // The address and search keyboards have the word prediction row, and a password field's guide is
    // Enter Password. BISCOTTI_WEB_KEYBOARD_GUIDES.
    bool keyboardGuides { true };
    // The console is asked to stay up while a video plays full screen or in the page. BISCOTTI_WEB_APD_VIDEO.
    bool apdVideo { true };
    // ZL and ZR are previous and next in the full-screen player for a playlist. BISCOTTI_WEB_PLAYER_SHOULDERS.
    bool playerShoulders { true };
    // The console's power-down notice shows on the TV a minute before it powers down. BISCOTTI_WEB_APD_NOTICE.
    bool apdNotice { true };
    // ZL and ZR together open find on the page, with Previous and Next on the GamePad. BISCOTTI_WEB_FIND.
    bool find { true };
    // Holding on a spot with no link, image, video or word to select also asks for a term. Needs find.
    // BISCOTTI_WEB_FIND_HOLD.
    bool findHold { true };
    // After Delete Cookies, a second question deletes the cache and the data sites keep, leaving
    // bookmarks and settings. BISCOTTI_WEB_DELETE_STORED.
    bool deleteStored { true };
    // A running marker in the data folder, written at start and removed at a clean exit. One left over
    // means the last run ended without closing: the start page opens and the saved tabs stay unloaded.
    // BISCOTTI_WEB_CLEAN_EXIT.
    bool cleanExit { true };
    // After a login form goes, the browser offers to save its user name and password, and fills a saved
    // one into the form. User Names and Passwords in Settings works. BISCOTTI_WEB_SAVED_LOGINS.
    bool savedLogins { true };
    // - and + together save the TV's and the GamePad's picture to the SD card. Off unless BISCOTTI_WEB_SCREENSHOT=1.
    bool screenshot { false };
    // The GamePad rumbles on a toolbar press and on an error page, never while a video plays. Off unless BISCOTTI_WEB_RUMBLE=1.
    bool rumble { false };
    // The keyboards for text show Copy and Paste beside the keys. BISCOTTI_WEB_COPY_PASTE.
    bool copyPaste { true };
    // The console's Parental Controls restriction on the browser asks for the PIN before any page loads. BISCOTTI_WEB_PARENTAL.
    bool parental { true };
    // Copy and Paste on a strip over swkbd's keys alone while a page field is edited in place. BISCOTTI_WEB_INLINE_EDIT.
    bool inlineEdit { true };
    // Page icons stay premultiplied and draw with UniversalPanes' premultiplied blend. BISCOTTI_WEB_PREMULTIPLIED.
    bool premultipliedIcons { true };
    // When a web page has loaded and the cookie jar can't keep cookies on the SD card, a dialog says
    // so, once a run. BISCOTTI_WEB_COOKIE_NOTICE.
    bool cookieNotice { true };
    // SE_BAR_WAITING repeats while a load runs past two seconds. It's the one switch that is off
    // unless BISCOTTI_WEB_WAITING_SOUND=1, since when the browser plays it isn't known.
    bool waitingSound { false };
};

// The right stick's press. Off the fit by more than a 32nd of a doubling, it goes back to the fit.
// At the fit, it zooms so the block in the middle, blockWidth view pixels across, fills
// screenWidth, but not under the fit or over 1.41391, and a fit over 1.2 stays put. No block is 0.
double stickZoomTarget(double current, double fit, double blockWidth, double screenWidth);

// Reads the switches from the environment, and logs a line for each.
StockSwitches readStockSwitches(const std::function<void(const std::string&)>& log);

// A held button fires as it goes down, then again after 15 frames, then every 5, as the console
// browser's input mapper repeats them.
constexpr double kRepeatFirst = 15;
constexpr double kRepeatNext = 5;

class ButtonRepeat {
public:
    // held is the repeating buttons down now, and frames how many of the console browser's 60 a
    // second went by since the last step. Returns the buttons that fire now: every one that went
    // down, and the repeats of the last one pressed, which is the only one that repeats. A step long
    // enough for more than one repeat fires once.
    uint32_t step(uint32_t held, double frames);

private:
    uint32_t m_held { 0 };
    uint32_t m_repeating { 0 };
    double m_frames { 0 };
};

// X and the TV's curtain: open, a press closes it at once. Closed, letting go opens it, unless it's
// the press that closed it. Held 20 frames first with the show on, the show starts at the 20th and
// letting go is its hit.
constexpr double kCurtainFlourish = 20;

class CurtainButton {
public:
    enum class Action { None, Close, Open, ShowStart, ShowHit };
    // held is X now, closed whether the curtain is, and frames how many of the console browser's
    // 60 a second went by since the last step. With show off a long hold opens like a short one.
    Action step(bool held, bool closed, double frames, bool show = true);
    // Lets go of a press whose release won't be seen, for the HOME menu.
    void cancel();
    // How long the press has been down, in frames.
    double heldFrames() const { return m_frames; }

private:
    bool m_held { false };
    bool m_closedByPress { false };
    bool m_started { false };
    double m_frames { 0 };
};

// Whether the book opens the long way: never before, or 7 days on. A clock set back opens short.
bool longOpening(int64_t lastLong, int64_t now);

// What the book marks while a bookmark is carried over the spread showing: BetweenIndicator_01's
// frame on an empty slot or the carried one's own, or BetweenIndicator_00's bar in the gap before
// a taken slot, or after the last one on a page. A carried bookmark from higher up on the spread
// marks the gap after the slot it's over instead.
struct DropMark {
    enum class Kind { None, Frame, Bar };
    Kind kind { Kind::None };
    int slot { -1 };
    // For the bar, whether it goes under slot rather than over it.
    bool below { false };
};

constexpr int kSpreadSlots = 10;

// hovered is the slot under the finger, -1 for none, and spread the spread showing, 0 to 7.
DropMark dropMark(int hovered, bool hoveredEmpty, int lifted, int spread);

// Where the marks sit from the slot's middle, in GamePad pixels down: the frame 2 up, the bar 29
// up, and 31 down after a page's last slot.
constexpr float kFrameMarkY = -2;
constexpr float kBarMarkAboveY = -29;
constexpr float kBarMarkBelowY = 31;

// How many items a list shows, group labels included.
constexpr size_t kMaxListItems = 500;

size_t shownItems(size_t count);

// A bookmark as the start page's list sees it. score and lastVisit are kept with the bookmark,
// lastVisit in seconds since 1970 and 0 for never.
struct Favorite {
    int slot { 0 };
    std::string title;
    std::string url;
    uint32_t score { 0 };
    int64_t lastVisit { 0 };
};

// How many the start page lists.
constexpr int kFavoriteCount = 5;

// A bookmark's score after a while unvisited: the same for 7 days, then down to a fifth of it by
// day 60, slowly at first.
double decayedScore(uint32_t score, int64_t lastVisit, int64_t now);

// Opening a bookmark from the book or the start page.
void visit(uint32_t& score, int64_t& lastVisit, int64_t now);

// The start page's five: the highest decayed score first, then the one visited last, then the
// later slot. Bookmarks never opened fill the rest.
std::vector<Favorite> favorites(std::vector<Favorite> bookmarks, int64_t now);

} // namespace BiscottiWeb
