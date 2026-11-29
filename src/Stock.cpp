#include "Stock.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace BiscottiWeb {

namespace {

bool on(const char* name)
{
    const char* value = getenv(name);
    return !value || strcmp(value, "0");
}

} // namespace

StockSwitches readStockSwitches(const std::function<void(const std::string&)>& log)
{
    StockSwitches switches;
    struct Row {
        const char* name;
        bool* value;
        const char* what;
    };
    const Row rows[] = {
        { "BISCOTTI_WEB_REPEAT", &switches.repeat, "held D-pad and stick directions repeat after 15 frames, then every 5" },
        { "BISCOTTI_WEB_OPTION_CAP", &switches.optionCap, "lists show their first 500 items" },
        { "BISCOTTI_WEB_FAVORITES", &switches.favorites, "the start page lists the five bookmarks opened most" },
        { "BISCOTTI_WEB_BOOK_FIRST", &switches.bookFirst, "the book opens the long way when it's been 7 days" },
        { "BISCOTTI_WEB_ASK_ENGINE", &switches.askEngine, "a search with no engine picked asks for one" },
        { "BISCOTTI_WEB_SYSTEM_PROXY", &switches.systemProxy, "the proxy page says when the system's proxy is on" },
        { "BISCOTTI_WEB_UA_LOCALE", &switches.userAgentLocale, "user agents carry the console's language and region" },
        { "BISCOTTI_WEB_LANGUAGES", &switches.languages, "requests and navigator.language carry the console's language and region" },
        { "BISCOTTI_WEB_PROGRESS_STEPS", &switches.progressSteps, "load bars move in steps of 1%" },
        { "BISCOTTI_WEB_DIALOG_MOTION", &switches.dialogMotion, "dialogs move in and out over a fading dim" },
        { "BISCOTTI_WEB_STATE_MOTION", &switches.stateMotion, "buttons play Decide, Unselect and the GamePad button's KeyDecide, the tab strip and TV bars play In and Out, the page bounces at a zoom limit" },
        { "BISCOTTI_WEB_TOP_BAR_HIT", &switches.topBarHit, "the top bar's Close, Settings, Start Page and Stop/Reload buttons take a touch down to 46 pixels" },
        { "BISCOTTI_WEB_PAD_NAV", &switches.padNav, "the left stick scrolls Settings and History, the D-pad and A work Settings and the book, the stick and -/+ work the image viewer, B in a player list returns to the settings list and B twice closes the manual" },
        { "BISCOTTI_WEB_SETTINGS_BACK", &switches.settingsBack, "Back from the proxy and logins pages returns to where Settings was scrolled and asks before throwing away what was typed" },
        { "BISCOTTI_WEB_DRAW_CACHE", &switches.drawCache, "the GamePad layer keeps the toolbar's and top bar's quads between frames and scale animations keep their text images" },
        { "BISCOTTI_WEB_PAGE_FADE", &switches.pageFade, "the page fades and settles around Back and Forward and fades in on a tab switch" },
        { "BISCOTTI_WEB_PROMPT", &switches.prompt, "prompt() asks in a dialog with a field" },
        { "BISCOTTI_WEB_CURTAIN", &switches.curtain, "X closes and opens the TV's curtain" },
        { "BISCOTTI_WEB_CURTAIN_SHOW", &switches.curtainShow, "holding X to open the curtain plays the spotlights, drum roll and stars" },
        { "BISCOTTI_WEB_BOOK_SPREAD", &switches.bookSpread, "the book opens at the spread it was left on" },
        { "BISCOTTI_WEB_BOOK_MARKS", &switches.bookMarks, "moving a bookmark marks where it would go" },
        { "BISCOTTI_WEB_BOOK_SWIPE", &switches.bookSwipe, "a swipe along a page of the book toward the spine turns it" },
        { "BISCOTTI_WEB_STICK_TOOLBAR", &switches.stickToolbar, "pressing the left stick hides and shows the toolbar" },
        { "BISCOTTI_WEB_STICK_ZOOM", &switches.stickZoom, "pressing the right stick zooms to the fit or the block in the middle" },
        { "BISCOTTI_WEB_FIELD_FOCUS", &switches.fieldFocus, "only a tap or A on a page's field brings up the keyboard" },
        { "BISCOTTI_WEB_FORM_CURSOR", &switches.formCursor, "the D-pad moves a cursor over the sign-in dialog's fields and buttons" },
        { "BISCOTTI_WEB_KEYBOARD_READS", &switches.keyboardReads, "the keyboard reads the GamePad itself when the engine's thread is busy" },
        { "BISCOTTI_WEB_PREDICT", &switches.predict, "a page field's keyboard has the word prediction row" },
        { "BISCOTTI_WEB_LIVE_TYPING", &switches.liveTyping, "a page field gets its text as it's typed" },
        { "BISCOTTI_WEB_KEYBOARD_ONLY", &switches.keyboardOnly, "a page field's keyboard is the keys alone, the page showing above" },
        { "BISCOTTI_WEB_KEYBOARD_SCROLL", &switches.keyboardScroll, "the page lifts so a field under the keys shows above them" },
        { "BISCOTTI_WEB_LONE_TAB_X", &switches.loneTabX, "the only tab has an X that goes back to the start page" },
        { "BISCOTTI_WEB_WINDOW_CLOSE", &switches.windowClose, "a page's window.close() closes its tab" },
        { "BISCOTTI_WEB_POPUP_RULES", &switches.popupRules, "a page opens a window only for a tap on the tab showing" },
        { "BISCOTTI_WEB_LEAVE_SITE", &switches.leaveSite, "a page with unsaved work asks before it's left" },
        { "BISCOTTI_WEB_ICON_RELOAD_WAIT", &switches.iconReloadWait, "the start page reloads for new icons only when nothing is touching" },
        { "BISCOTTI_WEB_TOUCH_MARK", &switches.touchMark, "the TV marks the finger while a drag scrolls" },
        { "BISCOTTI_WEB_DRAG_PAGE", &switches.dragPage, "a drag on a part of the page that takes the finger as the mouse, like a map, goes to the page" },
        { "BISCOTTI_WEB_SUGGEST_ROOM", &switches.suggestRoom, "the page lifts a field's keys further so a suggestion list under the field shows" },
        { "BISCOTTI_WEB_SITE_ICONS", &switches.siteIcons, "the start page and the book show site icons" },
        { "BISCOTTI_WEB_SOUNDS", &switches.sounds, "buttons and pages make the browser's sounds" },
        { "BISCOTTI_WEB_SOUND_TAIL", &switches.soundTail, "each sound ends in zeros and a fade, and goes on an idle voice first" },
        { "BISCOTTI_WEB_PLAYER_SOUNDS", &switches.playerSounds, "the video player's buttons and knob make the bar's sounds" },
        { "BISCOTTI_WEB_UI_SOUNDS_EXTRA", &switches.uiSoundsExtra, "taps, slid-off presses and scroll bars make the browser's sounds" },
        { "BISCOTTI_WEB_AUDIO_CONTROLS", &switches.audioControls, "an <audio controls> shows the inline bar" },
        { "BISCOTTI_WEB_CAPTIONS", &switches.captions, "a video's subtitles and captions draw over its picture, with CC and Y in full screen" },
        { "BISCOTTI_WEB_INLINE_SPINNER", &switches.inlineSpinner, "a <video> in the page shows the spinner while it waits for data" },
        { "BISCOTTI_WEB_PLAYER_MENU", &switches.playerMenu, "the video player's settings button and lists for captions, quality and speed, in place of HQ" },
        { "BISCOTTI_WEB_MII_SWAY", &switches.miiSway, "the toolbar's Mii sways and hops when tapped" },
        { "BISCOTTI_WEB_MII_MOTION", &switches.miiMotion, "the Mii moves between the toolbar and the open book, and repeats in the book" },
        { "BISCOTTI_WEB_AUTH_DIALOG", &switches.authDialog, "a 401 or 407 asks in the User Authentication dialog" },
        { "BISCOTTI_WEB_INFO_DIALOGS", &switches.infoDialogs, "page information and certificate errors show their details, scrolling" },
        { "BISCOTTI_WEB_STOCK_DIALOGS", &switches.stockDialogs, "the reset confirmation and the search engine question draw as the console browser's own dialogs" },
        { "BISCOTTI_WEB_HTTP_ERRORS", &switches.httpErrors, "an HTTP error answer with no body shows the error page" },
        { "BISCOTTI_WEB_RIPPLES", &switches.ripples, "a tap on the page puts a ripple on both screens" },
        { "BISCOTTI_WEB_CONTROL_RIPPLES", &switches.controlRipples, "a tap on a GamePad button puts the small ripple there" },
        { "BISCOTTI_WEB_LOADING_SCREEN", &switches.loadingScreen, "the loading screen covers the TV until the first page has loaded" },
        { "BISCOTTI_WEB_DROPDOWN", &switches.dropdown, "a page's select opens the browser's own dropdown list" },
        { "BISCOTTI_WEB_HOLD_MENU", &switches.holdMenu, "holding on a link, image or video opens the long-press menu" },
        { "BISCOTTI_WEB_IMAGE_VIEWER", &switches.imageViewer, "Image Preview shows an image on its own" },
        { "BISCOTTI_WEB_IMAGE_DISPLAY", &switches.imageDisplay, "Image Preview's Display button sends the picture to the TV alone" },
        { "BISCOTTI_WEB_FOCUS_FRAME", &switches.focusFrame, "the D-pad's frame goes around the link it lands on" },
        { "BISCOTTI_WEB_LINK_SHADE", &switches.linkShade, "a shade goes under the link a finger is on" },
        { "BISCOTTI_WEB_SELECT_FRAME", &switches.selectFrame, "corner marks go around the control a finger is on" },
        { "BISCOTTI_WEB_PAGE_SHADOW", &switches.pageShadow, "a soft shadow goes around the page on both screens" },
        { "BISCOTTI_WEB_DOUBLE_TAP", &switches.doubleTap, "a double tap zooms in on the block under it and back out" },
        { "BISCOTTI_WEB_TEXT_SELECT", &switches.textSelect, "holding on text selects it, with Copy and Search" },
        { "BISCOTTI_WEB_RESTORE_TABS", &switches.restoreTabs, "the tabs left open come back at the next start" },
        { "BISCOTTI_WEB_DEFAULT_BOOKMARKS", &switches.defaultBookmarks, "a first start has the default bookmarks" },
        { "BISCOTTI_WEB_HOLD_B", &switches.holdB, "holding B closes the tab showing" },
        { "BISCOTTI_WEB_NET_NOTICE", &switches.netNotice, "a load with no connection says to set one up in System Settings" },
        { "BISCOTTI_WEB_APD_VIDEO", &switches.apdVideo, "the console is asked to stay up while a video plays full screen or in the page" },
        { "BISCOTTI_WEB_PLAYER_SHOULDERS", &switches.playerShoulders, "ZL and ZR as previous and next in the full-screen player" },
        { "BISCOTTI_WEB_APD_NOTICE", &switches.apdNotice, "the power-down notice shows on the TV a minute before the console powers down" },
        { "BISCOTTI_WEB_KEYBOARD_GUIDES", &switches.keyboardGuides, "the address and search keyboards have the prediction row, a password field says Enter Password" },
        { "BISCOTTI_WEB_HOME_NIX", &switches.homeNix, "HOME is refused with a sign while the loading screen is up" },
        { "BISCOTTI_WEB_FATAL_DIALOG", &switches.fatalDialog, "an exception out of the loop says the browser will now close" },
        { "BISCOTTI_WEB_FOREGROUND_EVENT", &switches.foregroundEvent, "a page hears WiiUForeground when the browser comes back from the HOME Menu" },
        { "BISCOTTI_WEB_LOCAL_TEXT", &switches.localText, "the browser's own text is in the console's language where the message pack is there" },
        { "BISCOTTI_WEB_STRIP_HOLD", &switches.stripHold, "a tab a page opens keeps the strip up until a tap on the page" },
        { "BISCOTTI_WEB_TILT_SCROLL", &switches.tiltScroll, "ZL and ZR together start tilt scrolling with the GamePad" },
        { "BISCOTTI_WEB_LOUPE", &switches.loupe, "tilt scrolling shows the glowing frame, the rails and the tipping GamePad" },
        { "BISCOTTI_WEB_MII_TIPS", &switches.miiTips, "the Mii by the toolbar says tips and greetings in a balloon" },
        { "BISCOTTI_WEB_MANUAL", &switches.manual, "the start page's Manual button opens Biscotti Web's manual" },
        { "BISCOTTI_WEB_MANUAL_CHROME", &switches.manualChrome, "the manual shows its own toolbar, contents and the TV's key guide" },
        { "BISCOTTI_WEB_FIND", &switches.find, "ZL and ZR together find text on the page" },
        { "BISCOTTI_WEB_FIND_HOLD", &switches.findHold, "holding on a spot with nothing to select asks for a term to find" },
        { "BISCOTTI_WEB_DELETE_STORED", &switches.deleteStored, "Delete Cookies goes on to ask about the cache and site data" },
        { "BISCOTTI_WEB_SAVED_LOGINS", &switches.savedLogins, "logins are offered for saving and saved ones filled in" },
        { "BISCOTTI_WEB_CLEAN_EXIT", &switches.cleanExit, "a run that didn't end cleanly starts on the start page with the saved tabs unloaded" },
        { "BISCOTTI_WEB_COPY_PASTE", &switches.copyPaste, "the keyboards for text have Copy and Paste buttons" },
        { "BISCOTTI_WEB_PARENTAL", &switches.parental, "the console's Parental Controls restriction on the browser asks for the PIN first" },
        { "BISCOTTI_WEB_INLINE_EDIT", &switches.inlineEdit, "a page field edited in place has Copy and Paste over the keys" },
        { "BISCOTTI_WEB_PREMULTIPLIED", &switches.premultipliedIcons, "page icons draw premultiplied, with UniversalPanes' blend" },
        { "BISCOTTI_WEB_COOKIE_NOTICE", &switches.cookieNotice, "a dialog says when cookies can't be kept on the SD card" },
    };
    for (auto& row : rows) {
        *row.value = on(row.name);
        log(std::string("stock: ") + row.what + (*row.value ? ", " : " is off, ") + row.name + "=0" + (*row.value ? " for none" : ""));
    }
    const char* shot = getenv("BISCOTTI_WEB_SCREENSHOT");
    switches.screenshot = shot && !strcmp(shot, "1");
    log(switches.screenshot ? "stock: - and + together save both screens' pictures, BISCOTTI_WEB_SCREENSHOT=0 for none"
                            : "stock: no screenshots, BISCOTTI_WEB_SCREENSHOT=1 for - and + together to save them");
    const char* addressKeys = getenv("BISCOTTI_WEB_ADDRESS_KEYS");
    switches.addressKeys = addressKeys && !strcmp(addressKeys, "1");
    log(switches.addressKeys ? "stock: the address is typed on the keys alone with a blinking caret, BISCOTTI_WEB_ADDRESS_KEYS=0 for the full keyboard"
                             : "stock: the address uses the full keyboard, BISCOTTI_WEB_ADDRESS_KEYS=1 for the keys alone with a blinking caret");
    const char* rumble = getenv("BISCOTTI_WEB_RUMBLE");
    switches.rumble = rumble && !strcmp(rumble, "1");
    log(switches.rumble ? "stock: the GamePad rumbles on a press and an error, BISCOTTI_WEB_RUMBLE=0 for none"
                        : "stock: no rumble, BISCOTTI_WEB_RUMBLE=1 for a tick on a press and a double on an error");
    const char* tvCurtain = getenv("BISCOTTI_WEB_TV_CURTAIN");
    switches.tvCurtain = tvCurtain && !strcmp(tvCurtain, "1");
    log(switches.tvCurtain ? "stock: the TV starts with the curtain closed and X opens it, BISCOTTI_WEB_TV_CURTAIN=0 for the page on the TV"
                           : "stock: the TV starts with the page and X closes the curtain, BISCOTTI_WEB_TV_CURTAIN=1 for it closed at start");
    const char* amiibo = getenv("BISCOTTI_WEB_AMIIBO");
    switches.amiibo = amiibo && !strcmp(amiibo, "1");
    log(switches.amiibo ? "stock: pages hear the amiibo events from the NFC reader, BISCOTTI_WEB_AMIIBO=0 for none"
                        : "stock: no amiibo events, BISCOTTI_WEB_AMIIBO=1 to start the NFC reader for pages");
    const char* suggest = getenv("BISCOTTI_WEB_SEARCH_SUGGEST");
    switches.searchSuggest = suggest && !strcmp(suggest, "1");
    log(switches.searchSuggest ? "stock: a search typed on the keyboard shows the engine's suggestions as it's typed, BISCOTTI_WEB_SEARCH_SUGGEST=0 for none"
                               : "stock: no search suggestions, BISCOTTI_WEB_SEARCH_SUGGEST=1 for the engine's as a search is typed");
    const char* waiting = getenv("BISCOTTI_WEB_WAITING_SOUND");
    switches.waitingSound = waiting && !strcmp(waiting, "1");
    log(switches.waitingSound ? "stock: the waiting sound repeats while a load runs long, BISCOTTI_WEB_WAITING_SOUND=0 for none"
                              : "stock: no waiting sound, BISCOTTI_WEB_WAITING_SOUND=1 for one");
    if (!on("BISCOTTI_WEB_HISTORY"))
        switches.historyPages = 0;
    log(switches.historyPages ? "stock: 16 pages back and forward a tab, BISCOTTI_WEB_HISTORY=0 for the engine's 100"
                              : "stock: the engine's 100 pages back and forward, BISCOTTI_WEB_HISTORY=0");
    return switches;
}

uint32_t ButtonRepeat::step(uint32_t held, double frames)
{
    uint32_t down = held & ~m_held;
    m_held = held;
    if (down) {
        // The newest press takes over the repeat, the highest bit if two land together.
        m_repeating = 1u << (31 - __builtin_clz(down));
        m_frames = 0;
        return down;
    }
    if (!(held & m_repeating)) {
        m_repeating = 0;
        return 0;
    }
    // Repeats land at 15, 20, 25 and on frames after the press.
    auto repeats = [](double at) { return at < kRepeatFirst ? 0.0 : std::floor((at - kRepeatFirst) / kRepeatNext) + 1; };
    double before = m_frames;
    m_frames += frames;
    return repeats(m_frames) > repeats(before) ? m_repeating : 0;
}

bool longOpening(int64_t lastLong, int64_t now)
{
    return !lastLong || now - lastLong >= 7 * 24 * 60 * 60;
}

CurtainButton::Action CurtainButton::step(bool held, bool closed, double frames, bool show)
{
    bool pressed = held && !m_held;
    bool released = !held && m_held;
    m_held = held;
    if (pressed) {
        m_frames = 0;
        m_started = false;
        if (!closed) {
            m_closedByPress = true;
            return Action::Close;
        }
        m_closedByPress = false;
        return Action::None;
    }
    if (held) {
        m_frames += frames;
        if (show && closed && !m_closedByPress && !m_started && m_frames >= kCurtainFlourish) {
            m_started = true;
            return Action::ShowStart;
        }
        return Action::None;
    }
    if (!released)
        return Action::None;
    if (std::exchange(m_started, false))
        return Action::ShowHit;
    if (!closed || std::exchange(m_closedByPress, false))
        return Action::None;
    return Action::Open;
}

void CurtainButton::cancel()
{
    m_held = false;
    m_closedByPress = false;
    m_started = false;
    m_frames = 0;
}

double stickZoomTarget(double current, double fit, double blockWidth, double screenWidth)
{
    if (std::abs(std::log2(current) - std::log2(fit)) > 1 / 32.0)
        return fit;
    if (blockWidth <= 0 || fit > 1.2)
        return current;
    return std::clamp(screenWidth / blockWidth, fit, std::max(fit, 1.41391));
}

DropMark dropMark(int hovered, bool hoveredEmpty, int lifted, int spread)
{
    int first = spread * kSpreadSlots;
    if (hovered < first || hovered >= first + kSpreadSlots)
        return { };
    if (hovered == lifted || hoveredEmpty)
        return { DropMark::Kind::Frame, hovered, false };
    int gap = hovered - first;
    if (lifted >= first && lifted < hovered)
        ++gap;
    if (gap == kSpreadSlots / 2 || gap == kSpreadSlots)
        return { DropMark::Kind::Bar, first + gap - 1, true };
    return { DropMark::Kind::Bar, first + gap, false };
}

size_t shownItems(size_t count)
{
    return std::min(count, kMaxListItems);
}

double decayedScore(uint32_t score, int64_t lastVisit, int64_t now)
{
    constexpr int64_t kDay = 24 * 60 * 60;
    int64_t elapsed = now - lastVisit;
    if (elapsed / kDay < 7)
        return score;
    double fade = std::min(static_cast<double>(elapsed - 7 * kDay) / (53 * kDay), 1.0);
    return score * (1 - 0.8 * fade * fade * fade);
}

void visit(uint32_t& score, int64_t& lastVisit, int64_t now)
{
    score = static_cast<uint32_t>(decayedScore(score, lastVisit, now) + 0.49) + 1;
    lastVisit = now;
}

std::vector<Favorite> favorites(std::vector<Favorite> bookmarks, int64_t now)
{
    std::sort(bookmarks.begin(), bookmarks.end(), [now](const Favorite& a, const Favorite& b) {
        double scoreA = decayedScore(a.score, a.lastVisit, now);
        double scoreB = decayedScore(b.score, b.lastVisit, now);
        if (scoreA != scoreB)
            return scoreA > scoreB;
        if (a.lastVisit != b.lastVisit)
            return a.lastVisit > b.lastVisit;
        return a.slot > b.slot;
    });
    if (bookmarks.size() > static_cast<size_t>(kFavoriteCount))
        bookmarks.resize(kFavoriteCount);
    return bookmarks;
}

} // namespace BiscottiWeb
