// Browser.h's engine thread. Each loop, about 30 times a second, it reads the GamePad, takes the
// keyboard's answer, runs the engine, paints what changed of the tab showing into the Screen's
// buffer, and draws the shell again where what it shows changed. Every tab's page paints into that
// one buffer, and only the tab showing gets painted.

#include "Browser.h"
#include "OwnText.h"

#include "BoundedWait.h"

#include "Account.h"
#include "AdBlock.h"
#include "AdListDownload.h"
#include "AppRemotes.h"
#include "IdleScreen.h"
#include "BookmarkAddress.h"
#include "Bookmarks.h"
#include "CardFile.h"
#include "BiscottiLog.h"
#include "CurtainTrace.h"
#include "ButtonHold.h"
#include "DefaultBookmarks.h"
#include "ElementPlayers.h"
#include "Heartbeat.h"
#include "Mii.h"
#include "Mii3D.h"
#include "Parental.h"
#include "MemoryAsk.h"
#include "YouTubePath.h"
#include "ProxyChoice.h"
#include "ProxyInput.h"
#include "ProxyPassword.h"
#include "QuestionQueue.h"
#include "Nfc.h"
#include "Messages.h"
#include "NetNotice.h"
#include "ParentalGate.h"
#include "UserData.h"
#include "PowerDown.h"
#include "profiler.h"
#include "BiscottiProfile.h"
#include "EnvDefaults.h"
#include "PageProfile.h"
#include "ImageShare.h"
#include "InputEdges.h"
#include "PadNav.h"
#include "History.h"
#include "Settings.h"
#include "UserFileAside.h"
#include "LoginStore.h"

#include "FullscreenPlayer.h"
#include "PageVideoMode.h"
#include "Layer.h"
#include "LayoutList.h"
#include "LayoutSlots.h"
#include "Look.h"
#include "PlayerMenu.h"
#include "PlayerTransport.h"
#include "PlayerPolicy.h"
#include "ScrollIndicators.h"
#include "ScrollMath.h"
#include "ScriptLimit.h"
#include "Shell.h"
#include "Desk.h"
#include "PageFade.h"
#include "ConsoleSettings.h"
#include "Stock.h"
#include "SiteIcons.h"
#include "FieldFocus.h"
#include "KeyboardTap.h"
#include "PageDrag.h"
#include "RunMarker.h"
#include "SavedTabs.h"
#include "PopupRules.h"
#include "FileTypes.h"
#include "TabRules.h"
#include "WindowClose.h"
#include "TestPages.h"
#include "CurlFetcher.h"
#include "HoldMenu.h"
#include "ImageViewerScreen.h"
#include "ManualScreen.h"
#include "Amiibo.h"
#include "ApdNotice.h"
#include "HomeNixPane.h"
#include "LoupePane.h"
#include "MiiTipsPane.h"
#include "LoadScreen.h"
#include "StartStages.h"
#include "LongPress.h"
#include "TouchRipple.h"
#include "TitleFiles.h"
#include "TvTouchMark.h"
#include "AuthDialog.h"
#include "DialogForm.h"
#include "DialogKinds.h"
#include "SearchSuggest.h"
#include "LastGameFile.h"
#include "SuspendedBalloon.h"
#include "MediaCues.h"
#include "UiSoundTriggers.h"
#include "UiSounds.h"
#include "UiTextures.h"
#include "VideoControls.h"
#include "Clipboard.h"
#include "CopyPaste.h"
#include "FindSession.h"
#include "DoubleTap.h"
#include "StartFavorite.h"
#include "StartClock.h"
#include "StartDigits.h"
#include "StartPageFit.h"
#include "StartPageIdentity.h"
#include "StartPageSounds.h"
#include "StartPageZoom.h"
#include "FocusFrame.h"
#include "InlineEdit.h"
#include "LinkShade.h"
#include "PageShadow.h"
#include "Rumble.h"
#include "ScreenshotPng.h"
#include "SelectFrame.h"
#include "SelectionBar.h"
#include "TabFind.h"
#include "TabSelection.h"
#include "TiltScroll.h"
#include "BiscottiBrowsing.h"
#include "ReleasePolicy.h"

#include <coreinit/debug.h>
#include <coreinit/energysaver.h>
#include <coreinit/systeminfo.h>
#include <coreinit/time.h>
#include <coreinit/title.h>
#include <proc_ui/procui.h>
#include <malloc.h>
#include <sysapp/launch.h>
#include <vpad/input.h>

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <exception>
#include <cstdarg>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <cstring>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <utility>
#include <vector>
#include <wiiucompat.h>

namespace BiscottiWeb {

const char* const kDataDir = "/vol/external01/wiiu/biscottiweb";

namespace {

const std::string kPlayerPath = std::string(kDataDir) + "/player.txt";

// Set when userData() wanted the user's own folder but the account slot couldn't be read.
bool accountUnknown;
// The account slot userData() read, 0 when it didn't read one.
int userSlot;

// The folder the signed-in user's bookmarks, settings and tabs are in, made on first use. Every
// user keeps the shared folder with BISCOTTI_WEB_PER_USER=0.
const std::string& userData()
{
    static const std::string folder = [] {
        const char* on = getenv("BISCOTTI_WEB_PER_USER");
        if (on && !strcmp(on, "0")) {
            logLine("users: one set of bookmarks, settings and tabs for everyone, BISCOTTI_WEB_PER_USER=0");
            return std::string(kDataDir);
        }
        int slot = accountSlot();
        userSlot = slot;
        logLine("users: account slot %d", slot);
        accountUnknown = userFolder(kDataDir, slot) == kDataDir;
        return prepareUserFolder(kDataDir, slot, accountId(), [](const std::string& line) { logLine("%s", line.c_str()); }, wiiu_files_fsync_here);
    }();
    return folder;
}

} // namespace

namespace {

constexpr uint32_t kStackSize = 8 * 1024 * 1024;
// What stop() gives the thread to finish the engine's shutdown before it logs a line a second, up to
// Present::kExitHoldMs.
constexpr unsigned kStopMs = 5000;
// Set on ProcUI's thread when the system takes the foreground for HOME, and read once a frame by the
// session, which closes the full-screen player.
std::atomic<bool> homeReleased { false };
// The engine stopped a page's script before memory ran out. Set on the engine thread's iterate.
std::atomic<bool> memoryRanOut { false };

uint32_t onForegroundReleased(void*)
{
    homeReleased = true;
    return 0;
}

// Set when the foreground comes back, read once a frame to tell the page.
std::atomic<bool> foregroundBack { false };

uint32_t onForegroundAcquired(void*)
{
    foregroundBack = true;
    return 0;
}

// The app's content, which startup reads everything it needs from, and nothing after: each read
// there waits on the system's content redirection, which can hold up the thread that drives the
// page.
const char* const kContent = "/vol/content";
// A load over this many ms logs what it waited on.
constexpr double kSlowLoadMs = 10000;
// How long Delete All User Names and Passwords waits on the SD card before it answers.
constexpr double kDeleteLoginsWaitMs = 10000;
// The most pixels across a page's icon is kept at.
constexpr int kMostIconAcross = 128;
// Zoom goes in GamePad pixels a page pixel takes, the console browser's unit, magnifying the page
// without laying it out again. The buttons step through these levels with the page's fit put in,
// and the right stick zooms anywhere between the first and last.
constexpr double kZoomLevels[] = { 0.5, 1, 1.41421356, 2, 2.82842712 };
constexpr int kZoomLevelCount = sizeof(kZoomLevels) / sizeof(kZoomLevels[0]);
constexpr double kZoomMin = kZoomLevels[0];
constexpr double kZoomMax = kZoomLevels[kZoomLevelCount - 1];
// A button's zoom takes this many frames to get there.
constexpr int kZoomFrames = 15;
// The right stick all the way up zooms in by this much each frame, in powers of 2, and eases in
// over kZoomBlendFrames from nothing to its tilt, starting no lower than kZoomBlendFloor.
constexpr double kStickZoomRate = 0.03;
constexpr double kZoomBlendFrames = 30;
constexpr double kZoomBlendFloor = 0.18;
constexpr double kZoomSnap = 0.005;
// The left stick counts as all the way over from kStickFull, for heldStickSpeed. It eases in the
// way the right stick's zoom does, over kStickBlendFrames divided by the zoom.
constexpr double kStickFull = 0.95;
constexpr double kStickBlendFrames = 30;
constexpr double kStickBlendFloor = 0.18;
constexpr double kStickSnap = 3;
// A page let go of mid-drag keeps going, slowing by kFlingSlowing a frame until it's under
// kFlingStop GamePad pixels a frame.
constexpr double kFlingSlowing = Present::kGlideSlowing;
constexpr double kFlingStop = Present::kGlideStop;
// The console browser's input runs 60 frames a second, and the loop steps these by the time gone.
constexpr double kFramesPerMs = 60 / 1000.0;
// How far a touch moves on either axis before it scrolls the page instead of clicking it, in
// GamePad pixels. The stock browser taps through 12 px and scrolls from 14. BISCOTTI_WEB_TAP_SLOP
// sets another.
constexpr int kDragDistance = 13;
// A touch target's name for the log.
const char* targetName(Target target)
{
    switch (target) {
    case Target::None:
        return "nothing";
    case Target::Close:
        return "close";
    case Target::Settings:
        return "settings";
    case Target::StartPage:
        return "start page";
    case Target::PageInfo:
        return "page info";
    case Target::Address:
        return "address";
    case Target::StopReload:
        return "stop/reload";
    case Target::Bookmarks:
        return "bookmarks";
    case Target::Back:
        return "back";
    case Target::Forward:
        return "forward";
    case Target::ZoomOut:
        return "zoom out";
    case Target::ZoomIn:
        return "zoom in";
    case Target::Tabs:
        return "tabs";
    case Target::Search:
        return "search";
    case Target::Page:
        return "page";
    case Target::StripTab:
        return "strip tab";
    case Target::StripClose:
        return "strip close";
    case Target::StripAdd:
        return "strip add";
    case Target::DialogButton:
        return "dialog button";
    case Target::DialogChoice:
        return "dialog choice";
    case Target::DialogField:
        return "dialog field";
    case Target::DialogRows:
        return "dialog rows";
    case Target::ListRow:
        return "list row";
    case Target::Outside:
        return "outside";
    case Target::Book:
        return "book";
    case Target::Setting:
        return "setting";
    case Target::History:
        return "history";
    }
    return "?";
}

// A Settings button's name for the log.
const char* settingName(SettingsItem item)
{
    switch (item) {
    case SettingsItem::None:
        return "nothing";
    case SettingsItem::Back:
        return "Back";
    case SettingsItem::Confirm:
        return "Confirm";
    case SettingsItem::Google:
    case SettingsItem::Yahoo:
        return "search engine";
    case SettingsItem::Cookies:
        return "Delete Cookies";
    case SettingsItem::Passwords:
        return "User Names and Passwords";
    case SettingsItem::Reset:
        return "Reset Save Data";
    case SettingsItem::Proxy:
        return "Proxy Settings";
    case SettingsItem::UserAgent:
        return "Set User Agent";
    case SettingsItem::DeveloperTools:
        return "Developer Tools";
    case SettingsItem::HelpEngine:
    case SettingsItem::HelpCookies:
    case SettingsItem::HelpPasswords:
    case SettingsItem::HelpReset:
    case SettingsItem::HelpProxy:
    case SettingsItem::HelpVersion:
        return "help button";
    case SettingsItem::ScrollArea:
        return "column";
    case SettingsItem::ScrollBar:
        return "scroll thumb";
    case SettingsItem::UseProxy:
    case SettingsItem::UseProxyAuthentication:
        return "check box";
    case SettingsItem::ProxyServer:
    case SettingsItem::ProxyPort:
    case SettingsItem::ProxyUser:
    case SettingsItem::ProxyPassword:
        return "proxy field";
    case SettingsItem::SaveLogins:
        return "Save User Names and Passwords";
    case SettingsItem::DeleteLogins:
        return "Delete All User Names and Passwords";
    case SettingsItem::BlockAds:
        return "Block Ads";
    case SettingsItem::UpdateAdList:
        return "Update List";
    case SettingsItem::BlockTrackers:
        return "Also Block Trackers";
    }
    return "?";
}

const char* bookItemName(BookItem item)
{
    switch (item) {
    case BookItem::None:
        return "none";
    case BookItem::Bookmark:
        return "bookmark";
    case BookItem::Edit:
        return "edit";
    case BookItem::Blank:
        return "blank";
    case BookItem::TurnBack:
        return "turn back";
    case BookItem::TurnForward:
        return "turn forward";
    case BookItem::StartPage:
        return "start page";
    case BookItem::Back:
        return "back";
    case BookItem::Add:
        return "add";
    case BookItem::EditDelete:
        return "delete";
    case BookItem::EditTitle:
        return "title";
    case BookItem::EditUrl:
        return "url";
    case BookItem::EditDone:
        return "done";
    }
    return "?";
}

// With BISCOTTI_WEB_FIELD_FOCUS=0, a text field that takes focus this many milliseconds after a tap
// or A brings up the keyboard. Later than that the page focused it itself, and A on it brings the
// keyboard up.
constexpr double kFocusFollowsInput = 800;
// The most bytes of a page's title the bars, tabs, bookmarks and history take.
constexpr size_t kPageTitleBytes = 512;
// A site icon fetch gives up past this many bytes of body, after decompression, or this many seconds.
constexpr size_t kSiteIconMaxBytes = 256 * 1024;
constexpr long kSiteIconSeconds = 10;
// How many of the page's console lines a load puts in the log, so a chatty page can't flood it.
constexpr int kConsoleLinesPerLoad = 20;
// How many tabs can be open. Nothing frees the engine's memory on its own, so the limit holds it.
constexpr size_t kMaxTabs = 6;
// How long the strip of tabs stays up after a page opens a tab by itself, in milliseconds.
constexpr double kStripShown = 2000;

// The start page as a data: URL, made at startup from start.html, so going to it or back to it
// never reads a file. Empty until then.
std::string startPageURL;
// start.html as read, and what every start page's address starts with whatever favorites it lists.
std::string startPageTemplate;
// The script with the date and time glyph strips, empty when the digit fonts didn't load.
std::string startDigitsPage;
std::string startPagePrefix;

bool isStartPage(const std::string& url)
{
    return !startPagePrefix.empty() && !url.compare(0, startPagePrefix.size(), startPagePrefix);
}
// The console browser's error page with its three blanks, read at startup.
std::string errorTemplate;
// imageshare.html as read, the page the Image Share bookmark shows while imageshare.url is empty.
std::string imageSharePage;
// manual.html as read, the page the start page's Manual button opens.
std::string manualPage;
// about.html as built, with the version, the commit and the notices in it.
std::string aboutPage;

double nowMs()
{
    return OSTicksToMicroseconds(OSGetSystemTime()) / 1000.0;
}

// Runs work on the SD card writer, after everything handed to it before.
void onWriter(std::function<void()> work)
{
    wiiu_writer_call([](void* context) {
        std::unique_ptr<std::function<void()>> job(static_cast<std::function<void()>*>(context));
        (*job)();
    }, new std::function<void()>(std::move(work)));
}

// What Reset Save Data handed the writer, and how it went.
struct ResetWait {
    std::atomic<bool> done { false };
    // A file that was there and couldn't be removed.
    std::atomic<bool> failed { false };
};

// How long Reset Save Data waits on the writer before it says the data may not all be gone.
constexpr double kResetWaitMs = 10000;

// The sampling profiler on the engine thread, with profile.txt in the data folder (PageProfile.h has
// when a load starts one and what the file says). profile-N.bin is written when its time is up or
// the next profile starts, N counting from 1 each run. profile.py in webtest reads it.
struct PageProfile {
    bool enabled { false };
    bool active { false };
    PageProfileSettings settings;
    unsigned number { 0 };
    double startedAt { 0 };
    // The tab whose load started it, for the end line.
    int page { 0 };
    const char* volatile step { "page" };
} pageProfile;

void readPageProfile()
{
    std::string text;
    if (!Present::readFile(std::string(kDataDir) + "/profile.txt", text, 64 * 1024))
        return;
    pageProfile.enabled = true;
    std::vector<std::string> lines;
    Biscotti::ProfileBackend::splitLines(text, lines);
    for (const auto& line : lines)
        pageProfile.settings.read(line.c_str());
    logLine("page-mix: profiling each page load every %u us for %u s, loads within %.0f s of a start go in the same profile",
        pageProfile.settings.interval, pageProfile.settings.seconds, kProfileFoldMs / 1000);
}

// where is the profiled tab's address as the log may show it.
void finishPageProfile(const std::string& where)
{
    if (!pageProfile.active)
        return;
    pageProfile.active = false;
    Profiler::stop();
    char path[96];
    snprintf(path, sizeof(path), "%s/profile-%u.bin", kDataDir, pageProfile.number);
    std::string summary;
    Profiler::write(path, summary);
    logLine("page-mix: page %u end after %.1f s at %s, %s", pageProfile.number, (nowMs() - pageProfile.startedAt) / 1000, where.c_str(),
        summary.c_str());
}

// A tab's load started. where is what finishPageProfile gets for a profile this one ends.
void startPageProfile(int page, const std::string& where)
{
    double now = nowMs();
    if (!pageProfile.enabled || !loadStartsProfile(pageProfile.active, pageProfile.startedAt, now))
        return;
    finishPageProfile(where);
    ++pageProfile.number;
    if (!Profiler::start(pageProfile.settings.interval, pageProfile.settings.megabytes * 1024 * 1024, &pageProfile.step)) {
        logLine("page-mix: no memory to profile with");
        return;
    }
    pageProfile.active = true;
    pageProfile.startedAt = now;
    pageProfile.page = page;
    logLine("page-mix: page %u start, tab %d loading", pageProfile.number, page);
}

std::string trim(const std::string& text)
{
    size_t start = text.find_first_not_of(" \t\r\n");
    if (start == std::string::npos)
        return { };
    size_t end = text.find_last_not_of(" \t\r\n");
    return text.substr(start, end - start + 1);
}

std::string escapeHTML(const std::string& text)
{
    std::string out;
    for (char character : text) {
        switch (character) {
        case '&':
            out += "&amp;";
            break;
        case '<':
            out += "&lt;";
            break;
        case '>':
            out += "&gt;";
            break;
        case '"':
            out += "&quot;";
            break;
        default:
            out += character;
        }
    }
    return out;
}

// For a query string: letters, digits, -_.~ and every byte of a character past ASCII as they are,
// the rest, spaces too, as %XX.
std::string encodeQuery(const std::string& text)
{
    static const char digits[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char character : text) {
        if (std::isalnum(character) || character >= 0x80 || std::string_view("-_.~").find(character) != std::string_view::npos)
            out += static_cast<char>(character);
        else {
            out += '%';
            out += digits[character >> 4];
            out += digits[character & 15];
        }
    }
    return out;
}

// The first count characters of a UTF-8 string.
std::string firstCharacters(const std::string& text, size_t count)
{
    size_t at = 0;
    for (size_t seen = 0; at < text.size(); ++at) {
        if ((static_cast<unsigned char>(text[at]) & 0xc0) != 0x80 && seen++ == count)
            break;
    }
    return text.substr(0, at);
}

// Search takes up to this many characters, line breaks as spaces.
constexpr size_t kSearchLength = 100;
// The address field takes up to this many.
constexpr size_t kAddressLength = 1016;

// An address cut to count characters. One that's cut loses its user name and password first, so a
// long one can't push the host out of sight.
std::string cutAddress(const std::string& address, size_t count)
{
    std::string cut = firstCharacters(address, count);
    size_t host = address.find("://");
    if (cut.size() == address.size() || host == std::string::npos)
        return cut;
    host += 3;
    size_t end = address.find_first_of("/?#", host);
    size_t at = address.substr(host, end == std::string::npos ? end : end - host).rfind('@');
    if (at == std::string::npos)
        return cut;
    return firstCharacters(address.substr(0, host) + address.substr(host + at + 1), count);
}

// Unset searches Google, as Biscotti Web always has.
std::string searchURL(const std::string& terms, SearchEngine engine)
{
    std::string text = firstCharacters(terms, kSearchLength);
    std::replace(text.begin(), text.end(), '\r', ' ');
    std::replace(text.begin(), text.end(), '\n', ' ');
    // Yahoo! the console browser's way, less its partner tags, as Google's goes without rls.
    if (engine == SearchEngine::Yahoo)
        return "https://search.yahoo.com/search?p=" + encodeQuery(text) + "&ei=utf-8";
    return "https://www.google.com/search?client=wiiu&hl=en&ie=utf-8&oe=utf-8&q=" + encodeQuery(text);
}

bool startsWith(const std::string& text, const char* start)
{
    return !text.compare(0, std::strlen(start), start);
}

// The same with ASCII letters in either case, for a scheme.
bool startsWithAnyCase(const std::string& text, const char* start)
{
    size_t length = std::strlen(start);
    if (text.size() < length)
        return false;
    for (size_t index = 0; index < length; ++index) {
        if (std::tolower(static_cast<unsigned char>(text[index])) != std::tolower(static_cast<unsigned char>(start[index])))
            return false;
    }
    return true;
}

// What the address field's text means, by addressSearches. Anything that isn't searched for
// loads, over http without a scheme.
std::string addressToURL(const std::string& typed, SearchEngine engine)
{
    std::string text = firstCharacters(trim(typed), kAddressLength);
    if (text.empty())
        return { };
    if (text == kManualURL || text == kAboutBookmarkURL || text == kImageShareBookmarkURL)
        return text;
    if (addressSearches(text))
        return searchURL(text, engine);
    return startsWithAnyCase(text, "https://") || startsWithAnyCase(text, "http://") ? text : "http://" + text;
}

// An address as the log shows it: no user name or password, and nothing after ? or #, which can
// carry tokens. What was cut shows as ?... or #..., and a data: URL only as its size.
std::string forLog(const std::string& url)
{
    if (isStartPage(url))
        return "the start page";
    if (!url.compare(0, 5, "data:"))
        return "a data: URL of " + std::to_string(url.size()) + " bytes";
    std::string out = url;
    std::string cut;
    size_t end = out.find_first_of("?#");
    if (end != std::string::npos) {
        cut = out[end] == '?' ? "?..." : "#...";
        out.resize(end);
    }
    size_t scheme = out.find("://");
    if (scheme != std::string::npos) {
        size_t host = scheme + 3;
        size_t at = out.find('@', host);
        if (at != std::string::npos && at < out.find('/', host))
            out.erase(host, at + 1 - host);
    }
    return out + cut;
}

// Gives a fetcher the proxy applyProxy last chose, on the fetcher's own thread before a request.
void followProxy(Media::CurlFetcher& curl, const Media::CurlFetcher::Options& made, const FetchProxyBox& proxies, unsigned& seen)
{
    FetchProxy chosen;
    if (!proxies.changed(seen, chosen))
        return;
    Media::CurlFetcher::Options options = made;
    options.proxy = chosen.url;
    options.consoleProxy = chosen.console;
    curl.setOptions(std::move(options));
}

// Every address in a line of text cut the way forLog cuts one, for what a page prints. The text
// between addresses loses the values of credential-named pairs, like a bare location.search.
std::string cutAddresses(const std::string& text)
{
    std::string out;
    size_t at = 0;
    while (at < text.size()) {
        size_t scheme = text.find("://", at);
        if (scheme == std::string::npos) {
            out += historyCutSecretValues(text.substr(at));
            break;
        }
        // An address runs back over its scheme's name and on to the first space, quote or bracket.
        size_t start = scheme;
        while (start > at && (std::isalnum(static_cast<unsigned char>(text[start - 1])) || text[start - 1] == '+' || text[start - 1] == '-' || text[start - 1] == '.'))
            --start;
        size_t end = text.find_first_of(" \t\r\n\"'<>()`", scheme);
        if (end == std::string::npos)
            end = text.size();
        out += historyCutSecretValues(text.substr(at, start - at));
        out += forLog(text.substr(start, end - start));
        at = end;
    }
    return out;
}

// How many characters a UTF-8 string holds.
size_t characters(const std::string& text)
{
    size_t count = 0;
    for (unsigned char byte : text)
        count += (byte & 0xc0) != 0x80;
    return count;
}

const char* securityText(Biscotti::Security security)
{
    switch (security) {
    case Biscotti::Security::None:
        return "not HTTPS";
    case Biscotti::Security::Secure:
        return "secure";
    case Biscotti::Security::InsecureContent:
        return "HTTPS with parts over HTTP";
    case Biscotti::Security::Unverified:
        return "HTTPS with a certificate let through";
    }
    return "unknown";
}

// The host in an address, empty for one without, like a file: URL.
std::string hostOf(const std::string& url)
{
    size_t scheme = url.find("://");
    if (scheme == std::string::npos)
        return { };
    size_t start = scheme + 3;
    size_t end = url.find_first_of("/?#", start);
    std::string host = url.substr(start, end == std::string::npos ? std::string::npos : end - start);
    size_t at = host.rfind('@');
    return at == std::string::npos ? host : host.substr(at + 1);
}

// The heap in use, in MiB, for the log. From malloc's counter: mallinfo walks the whole heap with
// interrupts off on the calling core.
double heapInUse()
{
    return wiiu_malloc_in_use() / (1024.0 * 1024.0);
}

const char* const kCannotShowPage = "ErrorMessage_Brs_CannotShowPage";
const char* const kCannotShowURL = "ErrorMessage_Brs_CannotShowURL";
const char* const kCommonError = "ErrorMessage_Common";
const char* const kNoNetwork = "Epub_Dialog_NetworkNotAvailable";

struct LoadError {
    int code;
    const char* label;
};

// The console browser's error number and text for a failed load, by curl's error number when curl
// failed it and by WebKit's text otherwise. Curl's errors are 1000 on from its own numbers.
LoadError loadError(int curlError, const std::string& description)
{
    static const struct {
        int curlError;
        const char* label;
    } curlErrors[] = {
        { 1, kCannotShowURL },
        { 3, "ErrorMessage_Brs_InvalidUrl" },
        { 5, "ErrorMessage_Brs_ProxyConnection" },
        { 6, kCannotShowPage },
        { 7, kCannotShowPage },
        { 18, kCannotShowPage },
        { 22, kCannotShowPage },
        { 23, kCannotShowPage },
        { 26, kCannotShowPage },
        { 27, kCannotShowPage },
        { 28, kCannotShowPage },
        { 35, kCannotShowPage },
        { 37, kCannotShowPage },
        { 47, kCannotShowPage },
        { 52, kCannotShowPage },
        { 55, kCannotShowPage },
        { 56, kCannotShowPage },
        { 61, kCannotShowPage },
    };
    for (auto& each : curlErrors) {
        if (curlError == each.curlError)
            return { 1000 + each.curlError, each.label };
    }
    if (!curlError && startsWith(description, "This address can't be shown"))
        return { 1208, kCannotShowURL };
    return { 1200, kCommonError };
}

std::string base64(const std::string& bytes)
{
    static const char digits[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    for (size_t at = 0; at < bytes.size(); at += 3) {
        uint32_t group = static_cast<unsigned char>(bytes[at]) << 16;
        if (at + 1 < bytes.size())
            group |= static_cast<unsigned char>(bytes[at + 1]) << 8;
        if (at + 2 < bytes.size())
            group |= static_cast<unsigned char>(bytes[at + 2]);
        out += digits[group >> 18 & 63];
        out += digits[group >> 12 & 63];
        out += at + 1 < bytes.size() ? digits[group >> 6 & 63] : '=';
        out += at + 2 < bytes.size() ? digits[group & 63] : '=';
    }
    return out;
}

// The console browser's own error page, with its three blanks filled: the title, the heading and
// the message.
std::string errorPage(const LoadError& error)
{
    static const std::string plain = "<title>%s</title><p>%s</p><p>%s</p>";
    const std::string& page = errorTemplate.empty() ? plain : errorTemplate;
    const std::string code = errorCodeText(error.code);
    std::string message = escapeHTML(stockText(error.label));
    for (size_t at = message.find('\n'); at != std::string::npos; at = message.find('\n', at))
        message.replace(at, 1, "<br>");
    const std::string blanks[] = { code, code, message };
    std::string out;
    size_t at = 0;
    for (auto& blank : blanks) {
        size_t next = page.find("%s", at);
        if (next == std::string::npos)
            break;
        out.append(page, at, next - at);
        out += blank;
        at = next + 2;
    }
    out.append(page, at, std::string::npos);
    return out;
}

// A stick's position, as long as 1 at most. VPAD's own clamp is its only dead zone.
void stickPosition(const VPADVec2D& stick, double& x, double& y)
{
    x = stick.x;
    y = stick.y;
    double length = std::sqrt(x * x + y * y);
    if (length > 1) {
        x /= length;
        y /= length;
    }
}

// One finger on the GamePad's screen, sample by sample.
static CertificateFacts certificateFacts(const Biscotti::Certificate&);

struct Touch {
    enum class Phase {
        None,
        Began,
        Moved,
        Ended,
    };
    Phase phase { Phase::None };
    int x { 0 };
    int y { 0 };
    int startX { 0 };
    int startY { 0 };
    // How far it moved since the last sample.
    int dx { 0 };
    int dy { 0 };
    // Whether it moved far enough since it began to be a drag and not a tap.
    bool dragged { false };
};

// What the GamePad's input goes to.
enum class Mode {
    Page,
    Dialog,
    List,
    Book,
    Settings,
    History,
    Menu,
    Viewer,
};

// How long a finger rests on a bookmark before it picks it up to move.
constexpr double kBookHold = 500;
// How long a finger rests on a page in the history list before it asks to remove it.
constexpr double kHistoryHold = 700;
// A bookmark's title and address as the console browser keeps them, in characters.
constexpr size_t kBookmarkTitleLength = 255;

// The sounds a finger makes on what it lands on: as it lands, and as it slides off before it lifts.
// cancels is false for a row that a drag scrolls, since sliding off it is how the scroll begins.
struct PressSpec {
    Sound down { Sound::Count };
    Sound cancel { Sound::Count };
    bool cancels { false };
};

// The browser's digit fonts in the pack, and which of the layouts' two it is.
struct DigitFont {
    const char* file;
    int which;
    const char* name;
};
constexpr DigitFont kDigitFonts[] = { { "font/barimonoM.bffnt", 1, "barimonoM" }, { "font/barimonoL.bffnt", 2, "barimonoL" } };

// Hands the loaded fonts to the panes and makes the start page's glyph strips. Each font that
// didn't read or parse leaves its panes in the console's font, with a line saying why. Returns the
// start page's script, empty when nothing was made.
std::string loadDigitFonts(const Look& look)
{
    std::vector<std::string> entries;
    for (const DigitFont& digit : kDigitFonts) {
        const Present::Asset* asset = look.font(digit.file);
        std::string why;
        if (!asset) {
            logLine("digits: %s isn't there, so its panes stay in the console's font", digit.name);
            continue;
        }
        if (!bitmapFonts().set(digit.which, asset->bytes.data(), asset->bytes.size(), why)) {
            logLine("digits: %s didn't read (%s), so its panes stay in the console's font", digit.name, why.c_str());
            continue;
        }
        const Bffnt* font = bitmapFonts().get(digit.which);
        logLine("digits: %s read from the %s, %d px, line %d, cells %dx%d", digit.name, asset->fromTitle ? "title" : "packed copy", font->height(), font->lineFeed(),
            font->cellWidth(), font->cellHeight());
    }
    for (const StartDigitsSpec& spec : kStartDigits) {
        const Bffnt* font = bitmapFonts().get(spec.font);
        if (!font)
            continue;
        DigitStrip strip = makeDigitStrip(*font, spec.chars, spec.lineHeight, spec.lineSpace, spec.charSpace, spec.origin, spec.paneHeight, spec.color);
        SiteIcon icon;
        icon.width = strip.width;
        icon.height = strip.height;
        icon.pixels.resize(static_cast<size_t>(strip.width) * strip.height);
        for (size_t at = 0; at < icon.pixels.size(); ++at) {
            const uint8_t* p = &strip.rgba[at * 4];
            icon.pixels[at] = static_cast<uint32_t>(p[3]) << 24 | static_cast<uint32_t>(p[0]) * p[3] / 255 << 16 | static_cast<uint32_t>(p[1]) * p[3] / 255 << 8
                | static_cast<uint32_t>(p[2]) * p[3] / 255;
        }
        std::vector<uint8_t> png;
        if (!encodePng(icon, png)) {
            logLine("digits: the start page's %s strip didn't encode, so it stays in the page's font", spec.key);
            continue;
        }
        entries.push_back(digitEntry(spec.key, strip, "data:image/png;base64," + base64(std::string(png.begin(), png.end()))));
        logLine("digits: start page %s strip %dx%d px, %u bytes as PNG", spec.key, strip.width, strip.height, static_cast<unsigned>(png.size()));
    }
    return startDigitsScript(entries);
}

class Session {
public:
    Session(Present::Screen& screen, Present::GamePadInput& input, std::atomic<bool>& quitting,
        std::atomic<Present::VideoSource*>& videoSource, ConsoleSettings console, std::string miiName)
        : m_screen(screen)
        , m_input(input)
        , m_quitting(quitting)
        , m_videoSource(videoSource)
        , m_width(screen.pageWidth())
        , m_height(screen.pageHeight())
    {
        m_console = std::move(console);
        m_miiName = std::move(miiName);
    }

    void run();
    // Why run() stopped before the shell: the console browser's layouts didn't read. Empty after a
    // run that started.
    const std::string& refusal() const { return m_refusal; }

private:
    enum class Keyboard {
        None,
        Address,
        Search,
        Field,
        User,
        Password,
        BookmarkTitle,
        BookmarkUrl,
        ProxyServer,
        ProxyPort,
        ProxyUser,
        ProxyPassword,
        Pin,
        // The term for find on the page.
        Find,
        // A field of the dialog that's up.
        Form,
    };

    // A question of the app's own, which the loop answers when the user does.
    struct Question {
        std::string text;
        std::vector<std::string> buttons;
        std::function<void(int)> answered;
        std::string title;
        DialogForm form;
        bool check { false };
    };

    // A tab: its page, and what the shell shows for it while it's the one showing. What answers
    // later holds its id, not a pointer, since the tab can be closed by then.
    struct Page {
        // Numbers the tabs in the order they opened, for the log.
        int id { 0 };
        std::unique_ptr<Biscotti::Tab> tab;
        std::string address;
        std::string title;
        bool loading { false };
        // Whether the out-of-memory question came up since its last load started, so a page that
        // stays over the hard line asks once, not after every hard release.
        bool memoryAsked { false };
        // Whether a video has played since its last load started, so the cached pages go once a load.
        bool playReleased { false };
        // 0 to 1 while loading.
        double progress { 0 };
        Biscotti::Security security { Biscotti::Security::None };
        bool canGoBack { false };
        bool canGoForward { false };
        std::shared_ptr<const TabIcon> icon;
        // Its zoom, 0 for the fit, and whether a new address puts it back to the fit. A button's zoom
        // goes from zoomFrom to zoomTo from zoomStart on, 0 for none going. The right stick's zoom
        // moves zoomSpeed powers of 2 a frame, eased in by zoomBlend.
        double zoom { 0 };
        // The page zoom its tab has: the layout zoom, or 1 on the start page.
        double pageZoom { 1 };
        bool resetZoom { false };
        double zoomFrom { 0 };
        double zoomTo { 0 };
        double zoomStart { 0 };
        double zoomSpeed { 0 };
        double zoomBlend { 1 };
        // A double tap's zoom, about the point that puts the block across the view.
        TapZoomEase tapZoom;
        // How far down the GamePad it starts under the bars, the top bar's height on a new page.
        double topDrop { kTopBarHeight };
        // How far up the GamePad it goes past the end of its scroll, so its end shows above the toolbar.
        double bottomLift { 0 };
        // A main-frame load that failed, for the loop to show the error page for.
        std::string failedURL;
        std::string failedError;
        int failedCurlError { 0 };
        int failedStatus { 0 };
        // A list the page opened while it wasn't showing, for the loop to close.
        bool closePopup { false };
        // For the log: when the load going on started, 0 for none, the last address, and how many
        // console lines the load has sent.
        double loadStart { 0 };
        // Loads started, so a find knows when the same address got a new document.
        unsigned loads { 0 };
        std::string loggedURL;
        int consoleLines { 0 };
        // A restored tab's address until it first shows, so it loads then and not at the start.
        std::string waitingURL;
        // What its window.wiiu.videoplayer answers, and what the page asked of the player.
        PageVideoMode videoMode;
        // Whether the saved login waits for the user to pick the form's field.
        LoginPick loginPick;
        // The dialogs its script has put up since the loop last had a turn.
        DialogRun dialogRun;
    };

    // An address for a tab to load once the loop gets to it.
    struct PendingLoad {
        int page;
        std::string url;
    };

    Biscotti::ViewClient viewClient(Page&);
    Biscotti::TabClient tabClient(Page&);
    void applyLook(const Look&, const std::vector<uint8_t>& skin, const std::string& skinFrom);
    void loop();
    // False when an exception left the loop.
    bool runLoop();

    Page& current() { return *m_pages[m_current]; }
    Page* pageById(int id);
    // The address of the tab the running profile follows, as the log shows it.
    std::string profiledAddress();
    int indexOf(const Page*) const;
    // Makes a tab, not yet loading anything, hidden unless it's the first.
    Page& openTab();
    // Only at the top of the loop, never under a page's own callback: hiding and showing a page
    // runs its script.
    void switchTab(int index);
    void closeTab(int index, bool askLeave = true);
    void logPage(const Page&, const char* fmt, ...) __attribute__((format(printf, 3, 4)));
    // What a page says, with where it's from when it isn't in the tab showing.
    std::string fromPage(const Page&, const std::string& text);

    Mode mode() const;
    void readInput();
    // The newest GamePad sample and the touch events since the last, false while the GamePad is gone.
    bool readGamePad(VPADStatus&);
    // Where the touch is in the GamePad's 854x480 pixels, as the last readGamePad left it.
    bool padTouch(int& x, int& y) const;
    Touch trackTouch(VPADStatus&);
    void abortTouch(Mode old);
    void logTouch() const;
    void pageInput(VPADStatus&, uint32_t pressed, const Touch&);
    void showPress();
    void activate(const Hit&);
    void pressKey(Target);
    void sound(Sound, double rate = 1, bool gamePadOnly = false);
    void uiSound(Sound);
    void touchSounds(const Touch&);
    void scrollSound(float before, float position, float limit, Sound end);
    PressSpec pressSpec(const Hit&) const;
    void playCues(const std::vector<Present::MediaControls::Cue>&);
    void clickPage(int x, int y);
    void clickPageAt(int pageX, int pageY);
    bool pagePoint(int x, int y, int& pageX, int& pageY);
    void beginPageDrag(int x, int y);
    void endPageDrag(int x, int y);
    void readRemotes(VPADStatus&);
    void tiltChord(uint32_t& pressed);
    void tiltStep(const VPADStatus&);
    void tiltStop(const char* why);
    void remotesOnPage();
    // A Wii Remote pointing at the TV while the player is up: it points at the TV's copy of the bar.
    void remotesInPlayer();
    // Previous or next from the player's transport row.
    void stepPlayer(Page&, const Biscotti::MediaElement&, const std::vector<Biscotti::MediaElement>&, int direction);
    void scrollPage(double x, double y);
    void logStickStart(double x, double y, ScrollMove move);
    void logDragStart(double dx, double dy, ScrollMove move);
    // What the frames since the last loop do to the page: the sticks' scrolling and zoom, a fling
    // and a button's zoom going on.
    void stepFrames(VPADStatus&, const Touch&);
    void scrollGamePad(double x, double y);
    void scrollAtTouch(int x, int y, Biscotti::ScrollPhase phase);
    void stopFlingAtEnds();
    void logDrag();
    // The view fit across the GamePad, in GamePad pixels a page pixel with the page zoom counted.
    double fitZoom() const;
    double currentPageZoom() const;
    void followPageZoom(Page&, const std::string& url);
    double zoomOf(const Page&) const;
    // The zoom levels the buttons step through, with the fit put in.
    std::vector<double> zoomLevels() const;
    void zoomStep(Page&, int direction);
    void zoomByStick(Page&);
    // The start page ignores zoom, so these say whether a page is on it and log an input that was dropped.
    bool zoomLocked(const Page&) const;
    bool zoomIgnored(Page&, const char* input);
    void resetZoom(Page&);
    void setZoom(Page&, double zoom);
    void load(Page&, const std::string& url);
    void paint();
    // What one frame of the inline controls and the player works on, made under the page lock and
    // answered after it.
    struct VideoWork {
        std::vector<Biscotti::MediaElement> elements;
        Present::Rect screenBox;
        bool anchored { false };
        bool changed { false };
    };
    void runVideoControls();
    void collectVideoControls(VideoWork&);
    void answerVideoControls(VideoWork&);
    // Where the page goes on the GamePad, between the bars or under them.
    void placePage(bool log = true);
    int pageDrop();
    double liftRoom();
    void followPageDrop();
    void logPageExtent();
    // The scroll indicators for this loop: the page's scroll as it stands, and their look.
    void runIndicators();
    void runKeyboardLift();
    double fieldLift(bool room);
    void runTouchMark();
    void startSiteIcons();
    void runSiteIcons();
    void runStartReload();
    // Hands the 3D Mii's picture to the shell once it draws, and goes back to the 2D Mii if it
    // turns off.
    void startMii3D(const MiiRead&, const Image& face);
    void runMii3D();
    void keepBookIcon(const std::string& url, const uint32_t* pixels, int width, int height);
    std::string iconAddress(const std::string& url);
    bool videoControlsTouch(const Touch&);
    void runPlayer(Page&, const std::vector<Biscotti::MediaElement>&);
    void openPlayer(Page&, const Biscotti::MediaElement&, const char* why, double now);
    void releaseLater(const char* why);
    void openLighterYouTube(Page&, const std::string& embed);
    void closePlayer(const char* why, bool backToPage);
    void placePlayer();
    void openPlayerMenu(Page&, const Biscotti::MediaElement&, int row, Biscotti::MediaInput, bool fromSettingsList = false);
    void loadPlayerSites();
    void applySitePicks(Page&, const std::vector<Biscotti::MediaElement>&);
    void keepCaptionsPick(const std::string& host, const Biscotti::MediaElement&, int track);
    bool leavePageFullscreen(Page&, const Biscotti::MediaElement&, const char* why);
    void playerInput(VPADStatus&, uint32_t pressed, const Touch&);
    std::string pageInfo();
    DialogForm pageInfoDialog();

    void showKeyboard(Keyboard, const std::string& text, const std::string& hint, bool password = false);
    void showFieldKeyboard(const Biscotti::TextField&);
    void askKeyboard(const char* purpose, const char* field, const std::string& text, const std::string& hint, int maxLength, bool password,
        const Present::Screen::KeyboardLook& = { });
    void dropKeyboard(const char* why);
    static const char* keyboardName(Keyboard);
    static KeyboardUse keyboardUse(Keyboard, bool password);
    void fieldFocused(Page&, const Biscotti::TextField&);
    void keyboardAnswers();
    void liveTyping();

    // ask() and askText() wait for the answer, for what the page itself waits on. askLater() queues
    // a question that the loop answers.
    int ask(const std::string& text, std::vector<std::string> buttons, const std::string& title = { });
    bool askText(const std::string& hint, const std::string& text, std::string& result);
    bool askPrompt(const std::string& message, const std::string& text, std::string& result);
    void setCurtain(bool closed);
    void applyCurtain(bool closed, const char* how, bool silent = false);
    void noteCurtainX(bool held, double now);
    void startCurtainShow();
    void hitCurtainShow();
    void stepCurtainShow();
    void endCurtainShow(const char* why);
    void curtainSound(Sound);
    void askLater(const std::string& text, std::vector<std::string> buttons, std::function<void(int)> answered, const std::string& title = { }, DialogForm form = { }, bool check = false);
    // The sign-in dialog for a challenge, and the dialog form's input: a tap on a field, scrolling
    // its rows. The form as it stood when the last question was answered is in m_answeredForm.
    void askAuth(Page&, const std::string& host, const std::string& realm, bool proxy);
    bool formInput(uint32_t pressed, const Touch&);
    // The pick in the search engine question: a tap on a logo or Left and Right moves the check.
    bool kindInput(uint32_t pressed, const Touch&);
    void openSearchBand();
    void closeSearchBand(const char* why);
    void updateSearchBand();
    void runSuggestions();
    bool suggestTouch();
    std::map<int, std::unique_ptr<AuthFlow>> m_authFlows;
    DialogForm m_answeredForm;
    // The form of the page's alert or confirm while ask() waits on it, which has no queued question.
    DialogForm* m_askForm { nullptr };
    // The engine loop's beat, which a page's dialog waiting inside one of its passes keeps up.
    Present::Heartbeat::Pulse m_pulse;
    FormScroll m_formScroll;
    bool m_formDragging { false };
    int m_formEditing { -1 };
    void showQuestion();
    void answerQuestion(int answer);
    // The button chosen on the dialog that's up, or -1 for none yet.
    int dialogInput(uint32_t pressed, const Touch&);
    int dialogChoice(uint32_t pressed, const Touch&);
    void showDialogPress();
    void noteDialogCursor(uint32_t pressed, const Touch&);

    void openBook();
    void closeBook(bool chose);
    // Takes the book's slots and the add button's state from the bookmarks and the tab showing.
    void fillBook();
    void bookInput(const VPADStatus&, uint32_t pressed, const Touch&);
    // The D-pad's cursor over the spread's bookmarks, as the slot's number, -1 for none.
    void moveBookCursor(int across, int down);
    void openSettings();
    void showSettingsPage(SettingsPage);
    void startAdBlock();
    // Turns the engine's filter on or off to match the setting, the switch and the list.
    void applyAdBlock();
    void poseAdBlockRow();
    // The filter reads adblock.txt again, on its own thread, keeping the old one until it's done.
    void loadAdFilter();
    // Fetches the lists that are on, conditional when lists.txt has them, then puts adblock.txt
    // together. fetch false only puts it together, for Also Block Trackers turned off.
    void startAdListUpdate(const char* why, bool fetch);
    // Once a frame: the download's progress for Settings, its report, and the background check.
    void runAdLists();
    void settingsInput(const VPADStatus&, uint32_t pressed, const Touch&);
    // The D-pad's cursor over the page's buttons, and the stick's scroll, which share the frames since the last turn.
    void moveSettingsCursor(int direction);
    void moveSettingsAcross(int direction);
    std::vector<SettingsItem> settingsNavItems() const;
    double navFrames();
    // Back from the proxy and logins pages: asks first when what's showing isn't what's kept.
    void settingsBack();
    ProxyFields keptProxyFields() const;
    // The history list: opened from the book, rebuilt from the kept pages, and what a touch or button does on it.
    void openHistory();
    void closeHistory(bool toBook);
    void fillHistory();
    void historyInput(const VPADStatus&, uint32_t pressed, const Touch&);
    void historyActivate(HistoryItem, int row);
    void askRemoveHistory(const std::string& url);
    void askClearHistory();
    void recordHistory(const Page&);
    void settingsActivate(SettingsItem);
    void confirmProxy();
    void applyProxy();
    void resetSaveData();
    void clearBrowsingTraces();
    void openLogins();
    void confirmLogins();
    void loginSubmitted(Page&, const std::string& origin, const std::string& user, const std::string& password);
    void loginFormFocused(Page&, const std::string& origin);
    void fillSavedLogin(Page&, const std::string& origin);
    // The user picked the text field that has focus on the tab showing.
    void loginFieldPicked(Page&);
    // Whether a focus that lands now is the user's own, from a tap or A.
    bool userFocuses() const;
    // Whether a page's alert, confirm or prompt shows.
    bool pageDialogShows(Page&);
    const char* loginRefusal(const Page&, const std::string& origin) const;
    void pickUserAgent();
    void parentalGate(bool restricted, bool pinAllowed, std::function<void()> then);
    void bookActivate(const Hit&);
    void dropBookmark(int x, int y);
    void finishEdit();

    void openList(const Biscotti::Popup&);
    void listInput(VPADStatus&, uint32_t pressed, const Touch&);
    bool selectable(int index) const;
    std::vector<bool> pickable() const;
    void moveListHighlight(int direction);
    void scrollList(int rows);
    void chooseListItem(int index);

    // Takes the tab showing into the shell's state, and draws what changed.
    void redraw();

    Present::Screen& m_screen;
    Present::GamePadInput& m_input;
    std::vector<Present::GamePadEvent> m_padEvents;
    // The touch as the GamePad's events left it: down, where, and the speed it lifted at. A touch
    // that went down and up inside one read shows as down for one read and up the next, and a new
    // touch in the read its last one lifted in begins on the read after.
    PadTouchFold m_pad;
    // GAMEPAD_BISCOTTI_WEB_FLING: a let-go page glides at the lift speed GamePadInput works out, not the
    // last loop's move.
    bool m_liftFling { true };
    std::atomic<bool>& m_quitting;
    std::atomic<Present::VideoSource*>& m_videoSource;
    // What plays each page's <video> and <audio> elements, null with BISCOTTI_WEB_MEDIA_ELEMENTS=0.
    std::unique_ptr<Media::ElementPlayers> m_elementPlayers;
    int m_width;
    int m_height;
    std::unique_ptr<ScreenLayer> m_layer;
    std::unique_ptr<Shell> m_shell;
    // The inline controls over the page's videos, while the elements play. run() makes this and
    // m_player once the layouts are read, since a Scene sizes itself from its layout.
    std::unique_ptr<VideoControls> m_videoControls;
    bool m_videoControlsOn { false };
    // Where the page was on the GamePad and the TV when the controls last drew over it.
    Present::Rect m_videoControlsAt[2];
    // The full-screen player, on a page by id, with the zoom the screens last got, and whether the
    // next one opens with the video on the TV alone.
    std::unique_ptr<FullscreenPlayer> m_player;
    bool m_playerOn { false };
    // The player opened or closed after the page's controls were laid out, so they lay out again.
    bool m_videoControlsStale { false };
    PlayerPolicy m_playerPolicy;
    int m_playerPage { -1 };
    double m_playerZoom { 1 };
    bool m_tvOnlyNext { false };
    // Between a drag's BeginScrub and EndScrub on the player's timeline, whose seeks go straight to the element.
    bool m_playerScrubbing { false };
    // The controls go to the Screen with the page they were laid out on, and each frame draws them
    // where it draws that page. BISCOTTI_WEB_CONTROLS_WITH_PAGE=0 puts them on the app's layer.
    bool m_controlsWithPage { true };
    ShellState m_state;
    // How many of the shell's draw times have gone in the log.
    int m_artLines { 0 };

    std::vector<std::unique_ptr<Page>> m_pages;
    int m_current { 0 };
    // The tab to show from the next loop on, -1 for none, and whether the strip comes up with it.
    int m_switchTo { -1 };
    // Tabs whose page called window.close(), closed on the next loop.
    WindowCloseQueue m_windowCloses;
    bool m_announceSwitch { false };
    int m_nextId { 1 };
    // When the strip that came up by itself goes away, 0 for never.
    double m_stripCloseAt { 0 };
    bool m_netNoticeShown { false };
    // When AppliTitle's balloon came up, in milliseconds on nowMs(), -1 for none.
    double m_balloonSince { -1 };
    // WordSearch's suggestions while a search is typed: the page of them, the wait before asking, the thread
    // that asks and the part of the band a finger is holding.
    SuggestPager m_suggestPager;
    SuggestSchedule m_suggestSchedule;
    std::unique_ptr<SuggestFetcher> m_suggestFetcher;
    SuggestHit m_suggestHeld;
    bool m_suggestTouching { false };
    std::vector<PendingLoad> m_pendingLoads;

    // The console browser's sticks and buttons, or with BISCOTTI_WEB_STOCK_INPUT=0 both sticks
    // scrolling, B as Escape, ZL and ZR as page up and down, and no zoom out past the fit.
    bool m_stockInput { true };
    bool m_sticksOn { true };
    // BISCOTTI_WEB_TAP_SLOP, and drag.invert in settings.txt with BISCOTTI_WEB_DRAG_INVERT over it.
    int m_tapSlop { kDragDistance };
    bool m_dragInvert { false };
    // BISCOTTI_WEB_PAGE_BETWEEN_BARS and BISCOTTI_WEB_SCROLL_INDICATORS.
    bool m_betweenBars { false };
    // BISCOTTI_WEB_DRAG_EDGE_GUARD: a scroll on an axis with no room isn't sent to the engine.
    bool m_edgeGuard { true };
    // The GamePad gesture switches: axis lock, the wheel at the finger and the loop while touching.
    Present::GestureSettings m_gestures;
    Present::AxisLock m_axisLock;
    // Where in the view the next scrollPage happens and how, while a finger or a glide moves the
    // page. Phase None for the stick and the buttons.
    Biscotti::ScrollAt m_scrollAt;
    // BISCOTTI_WEB_LAYOUT_WIDTH's page zoom, BISCOTTI_WEB_PAGE_BELOW_BAR, and the drop the
    // GamePad's page box last got.
    double m_pageZoom { 1 };
    bool m_belowTopBar { true };
    int m_placedDrop { 0 };
    int m_liftLines { 0 };
    std::unique_ptr<ScrollIndicators> m_indicators;
    // The TV's mark where a drag's finger is, null with BISCOTTI_WEB_TOUCH_MARK=0, whether it drew
    // last loop, and how many drags have logged it.
    std::unique_ptr<TvTouchMark> m_touchMark;
    std::unique_ptr<TouchRipple> m_ripples;
    std::unique_ptr<TouchRipple> m_controlRipples;
    bool m_controlRipplesShown { false };
    bool m_ripplesShown { false };
    int m_rippleLines { 0 };
    void runRipples();
    void runLoupe();
    void runTips();
    bool tipTouch(const Touch&);
    void runLoadScreen();
    void runPower();
    void loadMessages(const Look&);
    void runHome();
    void runWaiting();
    std::unique_ptr<LoadScreen> m_loadScreen;
    std::unique_ptr<ApdNotice> m_apdNotice;
    AmiiboWatcher m_amiibo;
    NfcReader m_nfc;
    std::string m_amiiboInfo;
    double m_amiiboPolledAt { -1e9 };
    void runAmiibo();
    void amiiboRun(const AmiiboWatcher::Step&);
    std::unique_ptr<HomeNixPane> m_homeNix;
    std::unique_ptr<LoupePane> m_loupe;
    std::unique_ptr<MiiTipsPane> m_tips;
    const MiiTip* m_tipWaiting { nullptr };
    bool m_tipsPicked { false };
    bool m_tipsShown { false };
    bool m_longPlayDone { false };
    bool m_touchOnTip { false };
    double m_tipsSince { 0 };
    double m_tipsReadyAt { 0 };
    double m_tipsDrawnAt { 0 };
    bool m_loupeShown { false };
    double m_loupeDrawnAt { 0 };
    bool m_homeNixShown { false };
    ApdVideoKeeper m_apdVideo;
    bool m_videoPlaying { false };
    double m_apdPolledAt { -1e9 };
    bool m_apdNoticeShown { false };
    bool m_loadScreenShown { false };
    bool m_loadScreenEmitted { false };
    // The load screen's quads for the TV's cover, with a line the first time, for the gap between
    // the boot screen and the first frame of the app's own.
    void emitLoadScreen(std::vector<Quad>& quads)
    {
        if (!m_loadScreenEmitted) {
            m_loadScreenEmitted = true;
            logLine("loading screen: first frame handed to the screen at %.0f ms", nowMs());
        }
        m_loadScreen->emit(quads, m_width / 2.0f, m_height / 2.0f, nowMs());
    }
    void checkCookieJar(const Page&);
    bool m_cookieNoticeShown { false };
    void checkSettingsSaved();
    bool m_settingsNoticeShown { false };
    void checkLoginsSaved();
    bool m_loginsNoticeShown { false };
    void checkBookmarksSaved();
    bool m_bookmarksNoticeShown { false };
    // Reset Save Data's removes, and when they were asked for. Null when no reset waits on them.
    std::shared_ptr<ResetWait> m_resetWait;
    double m_resetAskedAt { 0 };
    void removeSaved(const std::string& path);
    void checkResetDone();
    // Set by the writer once it has run Delete All's job. Null when no Delete All waits on it.
    std::shared_ptr<std::atomic<bool>> m_deleteLoginsDone;
    double m_deleteLoginsAskedAt { 0 };
    // What there was before Delete All, for the log and its answer.
    size_t m_deletedLogins { 0 };
    size_t m_deletedNever { 0 };
    void checkLoginsDeleted();
    void checkAccount();
    bool m_accountNoticeShown { false };
    // The long-press menu and Image Preview, and what the press was on.
    std::unique_ptr<HoldMenu> m_holdMenu;
    std::unique_ptr<ImageViewerScreen> m_viewer;
    // The manual's own toolbar, contents and TV guide, with the address the manual loads at, the
    // button or contents spot a touch began on, and how far a drag on the contents has gone.
    std::unique_ptr<ManualScreen> m_manual;
    std::string m_manualAddress;
    // The packed pages opened so far, each data: URL with the biscottiweb: address it shows as.
    std::map<std::string, std::string> m_packedPages;
    ManualButton m_manualTouch { ManualButton::None };
    int m_tocTouch { ManualScreen::kTocNone };
    bool m_tocDragging { false };
    int m_tocDragY { 0 };
    bool m_manualMoving { false };
    LongPress m_longPress;
    Biscotti::HitTest m_holdHit;
    int m_heldX { 0 };
    int m_heldY { 0 };
    ViewerButton m_viewerTouch { ViewerButton::None };
    // The slot the D-pad's cursor is on in the book, -1 for none, and the button in Settings; when the stick's frames were last counted.
    int m_bookCursor { -1 };
    SettingsItem m_settingsCursor { SettingsItem::None };
    float m_settingsMainScroll { 0 };
    double m_navAt { 0 };
    int m_viewerStickZoom { 0 };
    // Set by the B that closes a player list, so the list's answer can open the settings list again.
    bool m_listBackKey { false };
    // When the bounce the manual's own Back started began, so a B while that one plays closes the manual.
    double m_manualBounceAt { -1 };
    double m_viewerOpened { 0 };
    // A touch on the stock list's scroll bar drags its thumb, and one resting on its edges scrolls it.
    bool m_listThumb { false };
    EdgeScroll m_listEdge;
    void openHoldMenu(int x, int y);
    void holdMenuInput(VPADStatus&, uint32_t pressed, const Touch&);
    void holdMenuChose(MenuEntry);
    void openImageViewer(const std::string& url);
    void closeImageViewer(const char* why);
    void startViewerClose(const char* why, bool key);
    const char* m_viewerCloseWhy { "" };
    void placeImageViewer();
    void viewerInput(const VPADStatus&, uint32_t pressed, const Touch&);
    void viewerZoom(int direction);
    void runHoldMenu();
    void runManual();
    bool manualInput(uint32_t& pressed, const Touch&);
    void manualTocInput(uint32_t pressed, const Touch&);
    void manualButton(ManualButton, bool key);
    void manualJump(int row);
    bool m_holdMenuMoving { false };
    // The frame around what the D-pad focused, and whether a D-pad press came since the last loop.
    std::unique_ptr<FocusFrame> m_focusFrame;
    std::unique_ptr<PageShadow> m_pageShadow;
    bool m_focusPressed { false };
    FocusFrameTimer::Pose m_focusPose;
    void runFocusFrame();
    // The shade under a link a finger is on and the corner marks around a control, from where the
    // touch began until it lifts or drags.
    std::unique_ptr<LinkShade> m_linkShade;
    std::unique_ptr<SelectFrame> m_selectFrame;
    PointedKind m_pointedKind { PointedKind::None };
    ViewRect m_pointedRect;
    PointedTimer::Pose m_shadePose;
    PointedTimer::Pose m_selectPose;
    void beginPointed(int x, int y);
    void runPointedFrames();
    // Double tap zoom on the GamePad.
    DoubleTap m_doubleTap;
    bool m_doubleTapOn { false };
    StartPageZoom m_startPageZoom;
    bool m_startPageFit { true };
    bool doubleTapZoom(int x, int y);
    void runTapZoom();
    // Text selection: the bar with Copy and Search, the page it's on, and the button a touch began on.
    std::unique_ptr<SelectionBar> m_selectionBar;
    TextSelection m_selection;
    Clipboard m_clipboard;
    int m_selectionPage { -1 };
    std::string m_selectionAddress;
    SelectionBar::Button m_selTouch { SelectionBar::Button::None };
    bool m_selectionMoving { false };
    bool selectionTouch(const Touch&);
    // Find on the page: ZL and ZR ask for a term, the bar's Previous and Next step through it, B ends it.
    bool findTouch(const Touch&);
    void findBegin(const std::string& term);
    void endFind(const char* why);
    void runFind();
    // - and + together: both screens' pictures, as PNGs in screenshots/ on the SD card.
    void takeScreenshots();
    int m_shots { 0 };
    // The GamePad's motor for a press or an error, if the switch is on and nothing is playing.
    void rumble(RumbleKind);
    RumbleGate m_rumbleGate;
    bool m_mediaPlaying { false };
    void findLabels();
    std::unique_ptr<SelectionBar> m_findBar;
    FindSession m_find;
    int m_findPage { -1 };
    std::string m_findAddress;
    unsigned m_findLoads { 0 };
    SelectionBar::Button m_findTouch { SelectionBar::Button::None };
    bool m_findMoving { false };
    // The strip with Copy and Paste over swkbd's keys alone while a page field is edited in place.
    void inlineEditTouch(VPADStatus&);
    void inlineEditChose(InlineEdit::Button);
    void runInlineEdit();
    std::unique_ptr<InlineEdit> m_inlineEdit;
    bool m_inlineMoving { false };
    bool m_inlineValid[2] { };
    void endSelection(const char* why);
    void selectionChose(SelectionBar::Button);
    void runSelection();
    WaitingLoop m_waiting;
    std::unique_ptr<UiSounds> m_sounds;
    // When the book opens after the Mii's hop, 0 for not.
    double m_bookOpenAt { 0 };
    unsigned m_soundsLogged { 0 };
    // The finger's press on a button, what it landed on, and the sounds that go with it.
    PressSounds m_press;
    Hit m_pressHit;
    PressSpec m_pressSpec;
    ScrollSounds m_scrollSounds;
    SoundLogGate<static_cast<size_t>(Sound::Count)> m_soundGate;
    unsigned m_stateLogs { 0 };
    // The page's bounce at a zoom limit or with nothing to go back to: when it began, the Desk's
    // animation it plays, and its scale now.
    bool m_limited { false };
    int m_limitedAnim { browser_ui::Desk::Anim_ZoomInLimited };
    double m_limitedAt { 0 };
    float m_limitedScale { 1 };
    void stepLimited();
    // The page's fade by Desk's tracks: the animations it plays one after the other (-1 for none),
    // which one is on, when that one began, and the alpha and scale they leave the page at.
    int m_fadeAnims[2] { -1, -1 };
    int m_fadeStep { 0 };
    double m_fadeAt { 0 };
    float m_fadeAlpha { 1 };
    float m_fadeScale { 1 };
    void startFade(const char* what, int first, int then);
    void stepFade();
    // The TV's page takes the Desk's scale like the GamePad's: its rest rect as it was drawn when the
    // scale first left 1, and whether it's been asked for a scaled one.
    Present::Rect m_tvRest;
    bool m_tvScaled { false };
    void placeTvPage();
    bool m_touchMarkShown { false };
    int m_touchMarkLines { 0 };
    // The scroll handed to the page since the indicators last looked, in view pixels, and the page
    // they looked at.
    int m_askedX { 0 };
    int m_askedY { 0 };
    int m_indicatorPage { -1 };
    bool m_indicatorLoading { false };
    // Their draws since the last cost line, and the CPU time those took.
    int m_indicatorDraws { 0 };
    double m_indicatorTime { 0 };
    double m_indicatorCostAt { 0 };
    int m_indicatorLines { 0 };
    StockSwitches m_extras;
    // What main read before the thread started, so each is read once.
    ConsoleSettings m_console;
    std::string m_miiName;
    std::string m_refusal;
    // A start page favorite's slot, opened on the next frame.
    int m_openFavorite { -1 };
    bool keptInPage(const Biscotti::MediaElement&) const;
    // BISCOTTI_WEB_PAGE_FULLSCREEN, and the video last left in the page's own fullscreen, 0 for
    // none.
    bool m_pageFullscreen { false };
    uint64_t m_keptInPage { 0 };
    // Videos that started playing and wait for their metadata or a settled layout before PlayerPolicy chooses.
    std::vector<uint64_t> m_pendingStarts;
    // Each site's last caption and quality picks from the player's lists, player.txt, and the
    // picks each element has had, PlayerMenu::kSitePick bits.
    PlayerMenu::Sites m_playerSites;
    UserFileAside m_playerFile { "media", logLine };
    bool m_playerSitesRead { false };
    std::map<uint64_t, PlayerMenu::SitePickState> m_sitePicksDone;
    static constexpr size_t kSitePicksDoneMax = 256;
    // The About page's test pages link, opened on the next frame.
    bool m_openTestPages { false };
    bool m_openManual { false };
    // Over this many MiB in use when a load starts, the cached pages go once it finishes. 0 never.
    int m_releaseMiB { 300 };
    Biscotti::ReleasePolicy m_release { 300 };
    // Why the cached pages go after the next Biscotti::iterate, so the release never runs inside a
    // callback from the page's script.
    const char* m_releaseFor { nullptr };
    bool m_consoleProxy { true };
    // The proxy applyProxy chose, for the site icon, suggestion and ad list fetches.
    std::shared_ptr<FetchProxyBox> m_fetchProxy { std::make_shared<FetchProxyBox>() };
    StartPageSounds m_startSounds;
    // The book opens the long way at most once a run.
    bool m_bookOpenedLong { false };
    std::string startPage();
    void startPageSound(StartPageSound event);
    // The address a biscottiweb: bookmark stands for, the one it's given for any other.
    std::string builtinAddress(const std::string& url);
    // The address the bar and page info show.
    std::string shownAddress(const std::string& address) const;
    // The tabs left open: read at the start, written out a few seconds after a change and at the end.
    void restoreTabs(bool unclean);
    bool m_runMarked { false };
    bool m_uncleanRun { false };
    void saveTabs(bool now);
    SavedTabsClock m_tabsClock;
    ButtonHold m_holdB;
    bool m_restoring { false };
    void withEngine(bool search, std::function<void()> then);
    ButtonRepeat m_repeat;
    double m_repeatAt { 0 };
    CurtainButton m_curtainButton;
    double m_curtainAt { 0 };
    // The flourish of a held X: rolling while X is down, then the hit and the opening.
    CurtainShowRun m_show;
    // BISCOTTI_WEB_CURTAIN_TRACE=1: null without it, so the show's frames do nothing extra.
    std::unique_ptr<CurtainTrace> m_curtainTrace;
    void traceCurtain(bool begin);
    // When X went down, -1 while it's up, for the log.
    double m_xDownAt { -1 };
    Keyboard m_keyboard { Keyboard::None };
    // What the TV says while the keyboard is up, empty for nothing.
    std::string m_keyboardNotice;
    // The tab a field's keyboard or a sign-in's is for.
    Page* m_keyboardPage { nullptr };
    bool m_fieldEnterOnOk { false };
    // Whether the field keyboard up is the keys alone, so the page shows above them.
    bool m_keyboardKeysOnly { false };
    // How far the page lifts to keep that field above the keys: where it's going, and how it eases
    // there, and what the page box was last placed with.
    double m_liftTarget { 0 };
    LiftMotion m_lift;
    int m_liftPlaced { 0 };
    // A live field keyboard's text as last put in the field, and how many times it went in.
    std::string m_liveTyped;
    unsigned m_livePushes { 0 };
    bool m_pressEnter { false };
    int m_pressEnterPage { 0 };
    std::string m_user;
    double m_lastInput { 0 };
    // When the last tap on the page was, so m_lastInput tells a tap from A.
    double m_lastTap { 0 };
    // What's being handled while the page gets it, for a field it focuses meanwhile.
    enum class UserInput {
        None,
        Tap,
        A,
    };
    UserInput m_userInput { UserInput::None };
    // Turns the loop has taken.
    unsigned m_turns { 0 };
    // The page a tap landed on while one of its fields had focus, till the next turn of the loop.
    Page* m_tapOnField { nullptr };

    std::deque<Question> m_questions;

    // The bookmark book and each bookmark's icon by address, all read at the start. With
    // BISCOTTI_WEB_BOOKMARKS=0 the toolbar's button does nothing.
    bool m_bookScreen { true };
    Bookmarks m_bookmarks { userData(), logLine };
    std::map<std::string, std::shared_ptr<const TabIcon>> m_bookIcons;
    // Fetches site icons for bookmarks with none kept, null with BISCOTTI_WEB_SITE_ICONS=0, how
    // many it's still on, and how many came back.
    std::unique_ptr<SiteIconFetcher> m_siteIcons;
    // Set at quit, so a fetch in flight gives up rather than holding the join.
    std::shared_ptr<std::atomic<bool>> m_iconsStop { std::make_shared<std::atomic<bool>>(false) };
    int m_iconsPending { 0 };
    // The last icon is in and the start page reloads when it's quiet.
    bool m_startReloadPending { false };
    // When a finger was last on the GamePad, negative for not yet.
    double m_lastTouchAt { -1 };
    int m_iconsFetched { 0 };
    // Each kept icon as a data: address for the start page, made once, and the console browser's
    // own globe for a bookmark with none.
    std::map<std::string, std::string> m_iconAddresses;
    std::string m_genericIcon;
    // When the finger on a bookmark went down, 0 for none going, and whether a bookmark being moved
    // turns the page when it gets to a tab, which it does once each time.
    double m_bookHoldStart { 0 };
    bool m_bookTabReady { false };
    // A swipe on the book's pages turns them, from the page the touch began on, once per touch, at
    // m_bookSwipePx across. BISCOTTI_WEB_BOOK_SWIPE and BISCOTTI_WEB_BOOK_SWIPE_PX.
    BookTurn::Side m_bookSwipeFrom { BookTurn::Side::None };
    bool m_bookSwiped { false };
    int m_bookSwipePx { BookTurn::kSwipe };
    // The console user's Mii picture, read at the start, for the toolbar and the book. With
    // BISCOTTI_WEB_MII=0 there's none.
    Image m_mii;
    // The 3D Mii, null unless BISCOTTI_WEB_MII3D=1, no Mii or once it's off, and its picture's id in the
    // layer, -1 until it draws.
    std::unique_ptr<Mii3D> m_mii3d;
    int m_miiFigure { -1 };
    bool m_settingsScreen { true };
    // The saved logins and the proxy's password, from logins.bin. The proxy's password is kept with
    // BISCOTTI_WEB_SAVED_LOGINS=0 too.
    std::unique_ptr<LoginStore> m_logins;
    SettingsStore m_settings { userData(), logLine };
    // The pages visited, with BISCOTTI_WEB_HISTORY_SCREEN on. Off, nothing is read, kept or shown.
    bool m_historyScreen { true };
    History m_historyList { userData(), logLine };
    // Where a drag on the history list began, the scroll then, and when a finger came down on a row, 0 for none.
    int m_historyDragY { 0 };
    float m_historyDragScroll { 0 };
    double m_historyHoldStart { 0 };
    // Block Ads: BISCOTTI_WEB_ADBLOCK, the list's state, whether the engine's filter is on, and the
    // counts adblock-log.txt gets.
    AdBlockSwitch m_adBlockSwitch { AdBlockSwitch::Settings };
    AdListState m_adList { AdListState::Missing };
    bool m_adBlockOn { false };
    AdBlockLog m_adBlockLog;
    // The list downloads: the thread, lists.txt as last read or written, the last run's error line,
    // whether the background check ran this start or still waits for the network, and when the
    // link was last asked about for it.
    std::unique_ptr<AdListUpdater> m_adLists;
    std::vector<AdListMeta> m_adListMeta;
    std::string m_adListError;
    bool m_adListRefreshed { false };
    bool m_adListRefreshWaiting { false };
    double m_adListLinkAsked { 0 };
    // What the Settings row last showed of a download, and when.
    static constexpr double kAdListRowMs = 250;
    double m_adListShownAt { 0 };
    std::string m_adListShownTitle;
    uint64_t m_adListShownReceived { 0 };
    uint64_t m_adListShownTotal { 0 };
    ParentalControls m_parental;
    // What the Parental Controls PIN lets through once it's entered, and the tries left for it.
    std::function<void()> m_afterPin;
    PinTries m_pin;
    // Parental Controls hold the browser back until the PIN is right: no page loads and no tabs come
    // back, and what the tabs hold isn't saved over the file.
    bool m_launchLocked { false };
    void launchGateAsk();
    void launchBlocked();
    void startTabs();
    // The Set User Agent choice, which every tab gets, and its agent, empty for the engine's own.
    int m_userAgent { kDefaultUserAgent };
    std::string m_userAgentString;
    bool m_stockUserAgent { false };
    // Where a drag on a settings page began, and the scroll then.
    int m_settingsDragY { 0 };
    float m_settingsDragScroll { 0 };
    // Where a list of the app's own sends its choice, null for a page's <select>.
    std::function<void(int)> m_listAnswered;

    uint32_t m_held { 0 };
    // Buttons that went down while the keyboard had the GamePad, the keyboard's until they lift.
    uint32_t m_keyboardButtons { 0 };
    TiltPad m_tilt;
    ShoulderPair m_shoulders;
    ShoulderPair m_findPair;
    ShoulderPair m_shotPair;
    double m_tiltLogAt { 0 };
    // The Wii Remotes and Pro Controllers main started, and the GamePad buttons theirs hold down.
    Present::RemotesPage m_remotes;
    // What a Wii Remote points at in the player, FullscreenPlayer's hover target.
    uint32_t m_playerHover { 0 };
    RemoteEdges m_remoteEdges;
    std::vector<Present::GamePadEvent> m_remoteButtons;
    bool m_touching { false };
    bool m_ignoreTouchUntilUp { false };
    Mode m_touchMode { Mode::Page };
    TouchOwner<Mode> m_touchOwner;
    Hit m_touchTarget;
    int m_touchStartX { 0 };
    int m_touchStartY { 0 };
    int m_touchX { 0 };
    int m_touchY { 0 };
    bool m_dragging { false };
    // The touch so far, for its log line: when it went down, what was under it, the farthest it got
    // from there on either axis, and its last frame's move in pixels a frame, what a drag let go of
    // flings at.
    double m_touchDownAt { 0 };
    double m_touchMovedAt { 0 };
    Hit m_touchDownHit;
    int m_touchFarthest { 0 };
    double m_touchSpeed { 0 };
    // The lift speed, in GamePad pixels a frame, from the touch's events.
    double m_liftSpeedX { 0 };
    double m_liftSpeedY { 0 };
    // The touch went down on one of the video controls, which get it all the way up, or on the
    // full-screen player's bar.
    bool m_touchOnVideoControls { false };
    bool m_touchOnPlayer { false };
    // The full-screen player's button the touch went down on, for its log line.
    const char* m_playerPart { "bar" };
    int m_listDrag { 0 };
    double m_scrollX { 0 };
    double m_scrollY { 0 };
    // Frames of the console browser's 60 a second not yet stepped, and when the last step was.
    double m_frames { 0 };
    double m_framesAt { 0 };
    // The left stick's scrolling in GamePad pixels a frame, its easing in, how many frames it's been
    // held all the way over and which way it pointed when that began.
    double m_stickX { 0 };
    double m_stickY { 0 };
    double m_stickBlend { 1 };
    int m_stickSteady { 0 };
    double m_stickStartX { 0 };
    double m_stickStartY { 0 };
    // A dragging finger's last move and a let-go page's glide, in GamePad pixels a frame, and when
    // the finger last moved.
    double m_dragX { 0 };
    double m_dragY { 0 };
    double m_dragAt { 0 };
    double m_flingX { 0 };
    double m_flingY { 0 };
    // The page a glide began on, so it stops when another shows.
    int m_flingPage { 0 };
    // What one touch's scrolls did, for the line when it lifts: moves asked of the engine and how far
    // the view went, in page pixels, the moves left out for no room, and the ones that didn't move
    // the view or moved it the other way.
    struct DragTally {
        int askedX { 0 };
        int askedY { 0 };
        int movedX { 0 };
        int movedY { 0 };
        int skipped { 0 };
        int stuck { 0 };
        int opposite { 0 };
    };
    DragTally m_tally;
    int m_tallyLines { 0 };
    // Whether the stick was pushed on the last frame and the drag of this touch has logged its
    // direction, so each scroll start logs once, and how many such lines went out.
    bool m_stickPushed { false };
    bool m_dragLogged { false };
    int m_startLines { 0 };
    // Whether the page takes the finger as the mouse where this touch went down, whether its drag
    // goes to the page that way, the moves it sent and how many such drags logged.
    bool m_rawStart { false };
    bool m_pageDrag { false };
    int m_pageDragMoves { 0 };
    int m_pageDragLines { 0 };
    // What a tap's click did to focus, so a field's keyboard goes after the click.
    TapFocus m_tapFocus;
    std::vector<Present::Rect> m_changed;
};

void Session::run()
{
    const char* earlyScreenSwitch = getenv("BISCOTTI_WEB_EARLY_SCREEN");
    const bool earlyScreen = !earlyScreenSwitch || strcmp(earlyScreenSwitch, "0");
    logLine("startup: the load screen %s, BISCOTTI_WEB_EARLY_SCREEN=0|1",
        earlyScreen ? "is drawn as soon as the look is loaded, before the bookmarks, history, logins, ad block and the Mii"
                    : "is drawn after the bookmarks, history, logins and ad block, before the Mii");
    StartStages stages(StartStages::order(earlyScreen));
    auto stage = [&stages](StartStage which) { logLine("%s", stages.enter(which, nowMs()).c_str()); };
    stage(StartStage::Engine);
    mkdir((std::string(kDataDir) + "/data").c_str(), 0777);
    readPageProfile();
    Biscotti::initialize(std::string(kDataDir) + "/data", std::string(kContent) + "/resources", [](const std::string& line) {
        logLine("%s", line.c_str());
    });
    Biscotti::setMemoryExhaustedHandler([] { memoryRanOut = true; });
    stage(StartStage::Look);
    // Everything the shell reads from the content and the console browser's look, read now.
    double contentStart = nowMs();
    std::string startHTML;
    if (!Present::readFile(std::string(kContent) + "/start.html", startHTML, SIZE_MAX))
        logError("start.html: can't read it");
    Present::TitleFiles titleFiles;
    // BISCOTTI_WEB_PACKED_FOLDER names a folder in kDataDir laid out like the content, read as the packed
    // copy in its place.
    std::string packedFolder = std::string(kContent) + "/";
    if (const char* folder = getenv("BISCOTTI_WEB_PACKED_FOLDER"); folder && *folder) {
        packedFolder = std::string(kDataDir) + "/" + folder + "/";
        logLine("look: the packed copy is %s", packedFolder.c_str());
    }
    Present::StdioAssetFiles packedFiles(packedFolder);
    bool digitsOn = true;
    auto look = std::make_unique<Look>(titleFiles, packedFiles);
    {
        const char* chosen = getenv("BISCOTTI_WEB_NATIVE_ASSETS");
        bool known;
        LookRequest request;
        request.source = lookSource(chosen, known);
        if (!known)
            logLine("look: BISCOTTI_WEB_NATIVE_ASSETS=%s isn't title, packed or auto, so auto", chosen);
        // The textures are known once the layouts are read, so they're checked after.
        request.layouts = slotLayoutIds();
        // The browser's text: US English, which every label has, and the console language's.
        request.messagePacks = { "US_English" };
        if (std::string local = messagePackName(m_console.language, m_console.region); local != "US_English")
            request.messagePacks.push_back(local);
        for (int sound = 0; sound < static_cast<int>(Sound::Count); ++sound)
            request.sounds.push_back(soundName(static_cast<Sound>(sound)));
        request.log = [](const std::string& line) { logLine("%s", line.c_str()); };
        // The browser's two digit fonts, for the tab count, the page numbers and the start page's clock.
        const char* digitsSwitch = getenv("BISCOTTI_WEB_BITMAP_DIGITS");
        digitsOn = !digitsSwitch || strcmp(digitsSwitch, "0");
        if (digitsOn) {
            request.fonts = { kDigitFonts[0].file, kDigitFonts[1].file };
            logLine("digits: the tab count, page numbers, date and time use the browser's digit fonts, BISCOTTI_WEB_BITMAP_DIGITS=0 for the console's font");
        } else
            logLine("digits: off, BISCOTTI_WEB_BITMAP_DIGITS=0");
        // The title's art and sounds as the last start read them, so a start reads one file and not
        // the title's packs.
        const char* cacheSwitch = getenv("BISCOTTI_WEB_LOOK_CACHE");
        bool cacheOn = !cacheSwitch || strcmp(cacheSwitch, "0");
        std::string cachePath = std::string(kDataDir) + "/look-cache.bin";
        // The title's textures and sounds come to about 8 MiB.
        constexpr size_t kLookCacheMax = 48u << 20;
        if (cacheOn) {
            double cacheStart = nowMs();
            std::vector<uint8_t> bytes;
            Present::readFile(cachePath, bytes, kLookCacheMax);
            size_t size = bytes.size();
            look->useCache(std::move(bytes));
            logLine("look: cache file %u KiB read in %.0f ms, BISCOTTI_WEB_LOOK_CACHE=0 reads the title every start",
                static_cast<unsigned>(size / 1024), nowMs() - cacheStart);
        } else
            logLine("look: no cache, the title every start, BISCOTTI_WEB_LOOK_CACHE=0");
        double lookStart = nowMs();
        look->load(request);
        logLine("look: %s in %.0f ms", look->fromCache() ? "from the cache" : "read", nowMs() - lookStart);
        if (const auto& fresh = look->freshCache(); cacheOn && !fresh.empty()) {
            wiiu_writer_save(cachePath.c_str(), fresh.data(), fresh.size());
            logLine("look: cache of %u KiB handed to the SD writer for the next start", static_cast<unsigned>(fresh.size() / 1024));
        }
    }
    // Every layout comes from the console browser's own files, so without them there's nothing to draw.
    auto layoutFiles = look->layoutFiles();
    std::string unread;
    if (layoutFiles.empty())
        unread = ownText("Own_Start_NoBrowser");
    else if (!fillLayoutSlots([&layoutFiles](const std::string& id) { return layoutFiles[id]; }, unread))
        unread = ownText("Own_Start_LayoutsUnreadable", { unread });
    else if (const Present::Asset* english = look->messagePack("US_English");
             !english || !Messages::active().load(std::string(english->bytes.begin(), english->bytes.end()), ""))
        unread = ownText("Own_Start_TextUnreadable");
    if (!unread.empty()) {
        logLine("look: no layouts, so no start: %s", unread.c_str());
        m_refusal = unread;
        Biscotti::shutdown();
        return;
    }
    logLine("look: %u layouts read", static_cast<unsigned>(layoutFiles.size()));
    m_videoControls = std::make_unique<VideoControls>();
    m_player = std::make_unique<FullscreenPlayer>();
    for (int id = 0; id < browser_ui::TextureCount; ++id) {
        if (const Present::Asset* asset = look->texture(textureSlotFile(id)))
            fillTextureSlot(id, asset->bytes.data(), asset->bytes.size());
    }
    std::vector<int> textureIds = layoutTextures(kPackagedLayouts, std::size(kPackagedLayouts), { SettingsScreen::kExtraTexture });
    look->checkTextures(textureFiles(textureIds));
    if (digitsOn)
        startDigitsPage = loadDigitFonts(*look);
    if (const Present::Asset* globe = look->favicon()) {
        std::vector<uint8_t> png = globe->bytes;
        SiteIcon icon;
        if (globe->format != Present::AssetFormat::Png && !(bflimIcon(globe->bytes.data(), globe->bytes.size(), icon) && encodePng(icon, png)))
            png.clear();
        if (!png.empty())
            m_genericIcon = "data:image/png;base64," + base64(std::string(png.begin(), png.end()));
        else
            logLine("look: the bookmark globe didn't decode, so a bookmark with no icon shows none");
    }
    errorTemplate = look->errorTemplate();
    if (!Present::readFile(std::string(kContent) + "/imageshare.html", imageSharePage, SIZE_MAX))
        logError("imageshare.html: can't read it");
    if (!Present::readFile(std::string(kContent) + "/manual.html", manualPage, SIZE_MAX))
        logError("manual.html: can't read it");
    if (!Present::readFile(std::string(kContent) + "/about.html", aboutPage, SIZE_MAX))
        logError("about.html: can't read it");
    std::string skinFrom;
    std::vector<uint8_t> skin = look->skin(std::string(kDataDir) + "/browser", skinFrom);
    applyLook(*look, skin, skinFrom);
    const double scriptLimit = scriptLimitSeconds(getenv("BISCOTTI_WEB_SCRIPT_LIMIT"));
    Biscotti::setScriptTimeLimit(scriptLimit);
    if (scriptLimit > 0)
        logLine("script: a script that runs %g s asks whether to stop, and Continue waits as long again, BISCOTTI_WEB_SCRIPT_LIMIT=<seconds>, 0 for no limit", scriptLimit);
    else
        logLine("script: no time limit, BISCOTTI_WEB_SCRIPT_LIMIT=<seconds>");
    // The sticks read clamped to a cross, VPAD's dead zone and the only one.
    VPADEnableStickCrossClamp(VPAD_CHAN_0);
    ProcUIRegisterCallback(PROCUI_CALLBACK_RELEASE, onForegroundReleased, nullptr, 120);
    ProcUIRegisterCallback(PROCUI_CALLBACK_ACQUIRE, onForegroundAcquired, nullptr, 120);
    const char* stockInput = getenv("BISCOTTI_WEB_STOCK_INPUT");
    m_stockInput = !stockInput || strcmp(stockInput, "0");
    logLine("input: %s", m_stockInput ? "the console browser's, BISCOTTI_WEB_STOCK_INPUT=0 for the old" : "the old, BISCOTTI_WEB_STOCK_INPUT=0");
    // A Menu launch closes the game first. The companion leaves its short name on the card.
    const char* overrideName = getenv("BISCOTTI_WEB_SUSPENDED_TITLE");
    auto title = balloonTitle(LastGame::kPath, OSTicksToSeconds(OSGetTime()), OSGetTitleID(),
        getenv("BISCOTTI_WEB_LAST_GAME"), overrideName);
    m_state.balloon = balloonText(title.name);
    m_balloonSince = m_state.balloon.empty() ? -1 : nowMs();
    logLine("balloon: last-game.txt %s%s, %s", title.outcome,
        overrideName && *overrideName ? ", BISCOTTI_WEB_SUSPENDED_TITLE" : "",
        m_state.balloon.empty() ? "hidden" : "shown");
    m_sticksOn = Present::TouchSettings::notOff(getenv("GAMEPAD_STICKS"));
    logLine("input: sticks %s", m_sticksOn ? "scroll and zoom, GAMEPAD_STICKS=0 for neither" : "off, GAMEPAD_STICKS=0");
    m_tapSlop = Present::GestureSettings::integerFrom(getenv("BISCOTTI_WEB_TAP_SLOP"), 1, 60, Present::GestureSettings::fromEnvironment().slop);
    m_longPress = LongPress(LongPress::kHoldMs, m_tapSlop);
    logLine("input: a touch that moves more than %d px on either axis drags, BISCOTTI_WEB_TAP_SLOP=<px> or GAMEPAD_TAP_SLOP=<px>", m_tapSlop);
    m_liftFling = Present::TouchSettings::notOff(getenv("GAMEPAD_BISCOTTI_WEB_FLING"));
    logLine("input: a let-go page glides at %s", m_liftFling ? "the lift speed over the last points, GAMEPAD_BISCOTTI_WEB_FLING=0 for the last loop's move"
                                                            : "the last loop's move, GAMEPAD_BISCOTTI_WEB_FLING=0");
    m_pageFullscreen = PlayerPolicy::pageFullscreenFrom(getenv("BISCOTTI_WEB_PAGE_FULLSCREEN"));
    logLine("media: %s", m_pageFullscreen ? "a video in a page's own fullscreen element stays in the page unless it has caption tracks, BISCOTTI_WEB_PAGE_FULLSCREEN=1"
                                         : "a page's own fullscreen of a <video> opens the player, playing or not, BISCOTTI_WEB_PAGE_FULLSCREEN=1 keeps a paused one in the page");
    m_releaseMiB = Present::GestureSettings::integerFrom(getenv("BISCOTTI_WEB_RELEASE_MIB"), 0, 2048, 300);
    m_release = Biscotti::ReleasePolicy(m_releaseMiB);
    if (m_releaseMiB)
        logLine("memory: a load that leaves a page with over %d MiB in use drops the cached pages after it, BISCOTTI_WEB_RELEASE_MIB=<MiB>, 0 keeps them", m_releaseMiB);
    else
        logLine("memory: cached pages kept after any page, BISCOTTI_WEB_RELEASE_MIB=0");
    const char* consoleProxy = getenv("BISCOTTI_WEB_CONSOLE_PROXY");
    m_consoleProxy = !consoleProxy || strcmp(consoleProxy, "0");
    logLine("proxy: the console's own proxy %s when the Proxy page's is off, BISCOTTI_WEB_CONSOLE_PROXY=0 for none", m_consoleProxy ? "applies" : "is left out");
    m_extras = readStockSwitches([](const std::string& line) { logLine("%s", line.c_str()); });
    m_screen.setKeyboardLog([](const std::string& line) { logLine("%s", line.c_str()); });
    m_screen.setKeyboardOwnReads(m_extras.keyboardReads);
    logLine("console: language %s, region %s, the system's proxy %s", m_console.language.c_str(), m_console.region.c_str(), m_console.proxy ? "on" : "off");
    loadMessages(*look);
    StartClockFormat::active() = StartClockFormat::fromPack(StartClockFormat::twelveHourFor(m_console.language, m_console.region));
    logLine("clock: %s and %s, %s", StartClockFormat::active().date.c_str(), StartClockFormat::active().time.c_str(),
        StartClockFormat::active().twelveHour ? "12 hour" : "24 hour");
    const std::pair<const char*, std::string> texts[] = {
        { "<!-- StartPage_Title -->", stockText("StartPage_Title") },
        { "<!-- StartPage_FavoriteBookmark -->", stockText("StartPage_FavoriteBookmark") },
        { "<!-- StartPage_ManualBtn -->", stockText("StartPage_ManualBtn") },
    };
    for (const auto& [marker, text] : texts) {
        if (size_t at = startHTML.find(marker); at != std::string::npos)
            startHTML.replace(at, strlen(marker), escapeHTML(text));
    }
    startPageTemplate = startHTML;
    startPageURL = "data:text/html;charset=utf-8;base64," + base64(startHTML);
    // The template's head through its title is the same in every start page, and no other built-in
    // page's.
    startPagePrefix = startPageURL.substr(0, std::min(startPageURL.size(), std::string("data:text/html;charset=utf-8;base64,").size() + startPageIdentityChars(startHTML)));
    logLine("start page: told from the other built-in pages by its first %u bytes", static_cast<unsigned>(startPageIdentityBytes(startHTML)));

    {
        // The captions' fonts go by the language and, for Chinese, the region.
        std::string lang = m_console.language + "-" + m_console.region;
        std::transform(lang.begin(), lang.end(), lang.begin(), [](unsigned char c) { return std::tolower(c); });
        CaptionOverlay::setLanguage(lang);
    }
    const char* stockAgent = getenv("BISCOTTI_WEB_STOCK_UA");
    m_stockUserAgent = stockAgent && *stockAgent && strcmp(stockAgent, "0");
    if (m_stockUserAgent) {
        m_userAgent = kWiiUUserAgent;
        m_userAgentString = stockUserAgent(m_console.region);
        logLine("user agent: the console browser's, NintendoBrowser/4.3.2.11274.%s, unset BISCOTTI_WEB_STOCK_UA for the engine's own", m_console.region.c_str());
    } else
        logLine("user agent: the engine's own, BISCOTTI_WEB_STOCK_UA=1 for the console browser's");
    if (m_extras.languages) {
        auto tags = acceptLanguages(m_console.language, m_console.region);
        Biscotti::setLanguages(tags);
        logLine("language: requests ask for %s%s, BISCOTTI_WEB_LANGUAGES=0 for the engine's own", tags[0].c_str(), tags.size() > 1 ? " then the language alone" : "");
    }
    // After initialize, which sets up the network and the console's audio the players use, and gone
    // before shutdown, which stops the audio.
    const char* elements = getenv("BISCOTTI_WEB_MEDIA_ELEMENTS");
    if (!elements || strcmp(elements, "0")) {
        Media::PagePlayer::Options options;
        options.caFile = Biscotti::trustRootsFile();
        options.userAgent = Biscotti::defaultUserAgent();
        options.log = [](const std::string& line) { logLine("media: %s", line.c_str()); };
        m_elementPlayers = std::make_unique<Media::ElementPlayers>(std::move(options));
        Biscotti::setElementPlayers(m_elementPlayers->factory(), m_elementPlayers->slowestRate(), m_elementPlayers->fastestRate());
        m_videoSource = &m_elementPlayers->videoSource();
        logLine("media: <video> and <audio> play, BISCOTTI_WEB_MEDIA_ELEMENTS=0 to turn them off");
        const char* autoplay = getenv("BISCOTTI_WEB_AUTOPLAY");
        bool gesture = !autoplay || strcmp(autoplay, "1");
        Biscotti::setMediaNeedsGesture(gesture);
        logLine("media: %s", gesture ? "nothing starts without a touch or a button press, BISCOTTI_WEB_AUTOPLAY=1 for WebKit's rule"
                                     : "WebKit's own autoplay rule, BISCOTTI_WEB_AUTOPLAY=1");
    } else
        logLine("media: <video> and <audio> are off, BISCOTTI_WEB_MEDIA_ELEMENTS=0");
    // After the engine, whose start hands fontconfig the console's fonts, which the shell draws with.
    m_layer = std::make_unique<ScreenLayer>(m_screen);
    const char* projected = getenv("BISCOTTI_WEB_PROJECTED_MAPS");
    if (projected && !strcmp(projected, "0")) {
        m_layer->setProjectedMaps(ScreenLayer::Projected::None);
        logLine("layer: button faces draw their face art alone, BISCOTTI_WEB_PROJECTED_MAPS=0");
    } else if (projected && !strcmp(projected, "all")) {
        m_layer->setProjectedMaps(ScreenLayer::Projected::All);
        logLine("layer: button faces and disabled buttons take their color from the projected map, BISCOTTI_WEB_PROJECTED_MAPS=all");
    } else
        logLine("layer: button faces take their color from the projected map, disabled ones don't, BISCOTTI_WEB_PROJECTED_MAPS=0|all");
    const char* barFaces = getenv("BISCOTTI_WEB_BAR_FACES");
    bool facesOn = !barFaces || strcmp(barFaces, "0");
    m_layer->setBarFaces(facesOn);
    logLine("layer: the bars' faces %s, BISCOTTI_WEB_BAR_FACES=0 for the face art alone",
        facesOn ? "add the projected map to the face art, as the browser's combine does" : "draw the face art alone, dark gray");
    const char* secondMaps = getenv("BISCOTTI_WEB_SECOND_MAPS");
    bool secondOn = !secondMaps || strcmp(secondMaps, "0");
    m_layer->setSecondMaps(secondOn);
    logLine("layer: second maps %s, BISCOTTI_WEB_SECOND_MAPS=0 for map 0 alone",
        secondOn ? "go on map 0 as their material's combine says" : "left out");
    const char* stockSpinner = getenv("BISCOTTI_WEB_SPINNER_STOCK");
    bool spinnerStock = !stockSpinner || strcmp(stockSpinner, "0");
    m_player->setSpinnerStock(spinnerStock);
    logLine("media: the player's spinner %s, BISCOTTI_WEB_SPINNER_STOCK=0 for the layout's size with no pattern",
        spinnerStock ? "draws at the browser's size with its pattern map" : "draws at the layout's size with no pattern");
    int textures = 0;
    size_t textureBytes = m_layer->load(textureIds, *look, textures);
    if (m_elementPlayers) {
        m_videoControls->setAudioBars(m_extras.audioControls);
        logLine("media: an <audio controls> %s", m_extras.audioControls ? "shows the inline bar" : "stays hidden, BISCOTTI_WEB_AUDIO_CONTROLS=0");
        m_videoControls->setInlineSpinner(m_extras.inlineSpinner);
        logLine("media: a <video> in the page %s", m_extras.inlineSpinner ? "shows the spinner while it waits, 4 s in, 1 s after a play, and plays Out when the wait ends" : "shows no spinner, BISCOTTI_WEB_INLINE_SPINNER=0");
        m_videoControls->load(skin, skinFrom, look->audioOnly(), *m_layer);
        m_videoControls->setCaptions(m_extras.captions);
        m_player->setCaptions(m_extras.captions);
        m_player->setShoulders(m_extras.playerShoulders);
        logLine("media: %s", m_extras.playerShoulders ? "ZL and ZR are previous and next in the full-screen player when it has them, BISCOTTI_WEB_PLAYER_SHOULDERS=0 for the page's"
                                                      : "ZL and ZR stay the page's in the full-screen player, BISCOTTI_WEB_PLAYER_SHOULDERS=0");
        m_videoControls->setMenu(m_extras.playerMenu);
        logLine("media: %s", m_extras.playerMenu ? "a video with captions, quality variants or speeds gets the settings button, inline and in the toolbar's quality slot, BISCOTTI_WEB_PLAYER_MENU=0 for HQ"
                                                 : "no settings button, the toolbar's quality slot steps up a variant, BISCOTTI_WEB_PLAYER_MENU=0");
        logLine("media: %s", m_extras.captions ? "a video's showing subtitles and captions draw over it, CC and Y in full screen, BISCOTTI_WEB_CAPTIONS=0 for none"
                                               : "no subtitles or captions drawn, BISCOTTI_WEB_CAPTIONS=0");
        m_videoControlsOn = true;
        const char* fullscreen = getenv("WEBKIT_FULLSCREEN");
        m_playerOn = !fullscreen || strcmp(fullscreen, "0");
        m_playerPolicy.setInline(PlayerPolicy::inlineFrom(getenv("BISCOTTI_WEB_VIDEO_INLINE")));
        m_playerPolicy.setAreaRule(PlayerPolicy::areaRuleFrom(getenv("BISCOTTI_WEB_VIDEO_AREA")));
        m_playerPolicy.setPageFullscreen(m_pageFullscreen);
        if (!m_playerOn)
            logLine("media: no full-screen player, WEBKIT_FULLSCREEN=0");
        else if (m_playerPolicy.videoInline())
            logLine("media: videos play in the page, the full-screen player opens on a video's fullscreen button and on a page's fullscreen of one, "
                    "BISCOTTI_WEB_VIDEO_INLINE=0 opens it on a play start (WEBKIT_FULLSCREEN=0 turns it off)");
        else
            logLine("media: the full-screen player opens on a <video>'s play start and its fullscreen button, BISCOTTI_WEB_VIDEO_INLINE=0 "
                    "(WEBKIT_FULLSCREEN=0 turns it off)");
        if (m_playerOn && m_playerPolicy.videoInline())
            logLine("media: %s", m_playerPolicy.areaRule() ? "a video with no area in the page (a link to a video file, or a hidden, tiny, off-screen or detached <video>) opens the player on a play start, sound stays, BISCOTTI_WEB_VIDEO_AREA=0"
                                                           : "a video with no area in the page plays where it is, BISCOTTI_WEB_VIDEO_AREA=0");
        const char* withPage = getenv("BISCOTTI_WEB_CONTROLS_WITH_PAGE");
        m_controlsWithPage = !withPage || strcmp(withPage, "0");
        logLine("media: the inline controls %s", m_controlsWithPage ? "go with the page they were laid out on, BISCOTTI_WEB_CONTROLS_WITH_PAGE=0 for the app's layer"
                                                                    : "go on the app's layer, BISCOTTI_WEB_CONTROLS_WITH_PAGE=0");
    }
    logLine("content: start.html %u bytes, error.html %u bytes, the look, %d of %u textures of %.1f KiB, read in %.0f ms, and nothing from %s after this",
        static_cast<unsigned>(startHTML.size()), static_cast<unsigned>(errorTemplate.size()), textures, static_cast<unsigned>(textureIds.size()),
        textureBytes / 1024.0, nowMs() - contentStart, kContent);
    auto buildShell = [&] {
        m_shell = std::make_unique<Shell>(m_screen, *m_layer, m_width, m_height);
        m_shell->setDialogMotion(m_extras.dialogMotion);
        m_shell->setStateMotion(m_extras.stateMotion);
        logLine("state motion: %s, BISCOTTI_WEB_STATE_MOTION=0 for the snapped states", m_extras.stateMotion ? "buttons play Decide, Unselect and KeyDecide, the tab strip and TV bars play In and Out, the page bounces at a zoom limit" : "off");
        m_shell->setTopBarReach(m_extras.topBarHit);
        logLine("top bar: Close, Settings, Start Page and Stop/Reload take a touch down to %d px, BISCOTTI_WEB_TOP_BAR_HIT=0 for the bar's own %d", m_extras.topBarHit ? kTopBarTouchHeight : kTopBarHeight, kTopBarHeight);
        logLine("pad nav: %s, BISCOTTI_WEB_PAD_NAV=0 for touch and B alone in Settings, the book and the viewer", m_extras.padNav ? "left stick scrolls Settings and History, D-pad and A in Settings and the book, stick and -/+ in the viewer" : "off");
        logLine("settings back: %s, BISCOTTI_WEB_SETTINGS_BACK=0 for the top of Settings and no question", m_extras.settingsBack ? "Back keeps the scroll and asks Discard only for typed changes" : "off");
        m_shell->setDrawCache(m_extras.drawCache);
        Scene::setTextHoldEnabled(m_extras.drawCache);
        logLine("draw cache: %s, BISCOTTI_WEB_DRAW_CACHE=0 to build the toolbar, top bar and animated text again every frame", m_extras.drawCache ? "toolbar and top bar quads kept between frames, scale animations keep their text images" : "off");
        m_shell->setBookMarks(m_extras.bookMarks);
        if (m_extras.loadingScreen) {
            m_loadScreen = std::make_unique<LoadScreen>(m_console.region == "JP");
            m_loadScreen->start(nowMs());
            m_shell->setTvCover([this](std::vector<Quad>& quads) { emitLoadScreen(quads); });
        }
    };
    if (earlyScreen) {
        buildShell();
        redraw();
        stage(StartStage::Screen);
    }
    stage(StartStage::Bookmarks);
    const char* bookScreen = getenv("BISCOTTI_WEB_BOOKMARKS");
    m_bookScreen = !bookScreen || strcmp(bookScreen, "0");
    if (m_bookScreen) {
        double bookStart = nowMs();
        bool read = m_bookmarks.load();
        if (m_extras.defaultBookmarks) {
            // Only a missing bookmarks.txt gets defaults at startup.
            struct stat bookInfo;
            bool bookThere = read || m_bookmarks.hasUnreadFile()
                || !stat((userData() + "/bookmarks.txt").c_str(), &bookInfo);
            if (int seeded = seedFirstStart(m_bookmarks, bookThere)) {
                m_bookmarks.save();
                logLine("bookmarks: first start, %d default bookmarks added, BISCOTTI_WEB_DEFAULT_BOOKMARKS=0 for none", seeded);
            }
        } else
            logLine("bookmarks: no default bookmarks, BISCOTTI_WEB_DEFAULT_BOOKMARKS=0");
        if (m_extras.bookSpread)
            m_state.book.spread = std::clamp(m_bookmarks.spread(), 0, kBookmarkPages / 2 - 1);
        if (const char* trace = getenv("BISCOTTI_WEB_CURTAIN_TRACE"); trace && !strcmp(trace, "1")) {
            m_curtainTrace = std::make_unique<CurtainTrace>();
            logLine("curtain trace: on, ctrace lines while the show plays, frame gaps over 20 ms, the roll's offset, AX frames a second");
        }
        if (m_extras.curtain && m_extras.tvCurtain) {
            m_state.curtain = true;
            m_state.curtainAtRest = true;
            logLine("curtain: closed at start, X opens it, BISCOTTI_WEB_TV_CURTAIN=0 for the page on the TV");
        } else if (m_extras.curtain)
            logLine("curtain: open at start, the page on the TV, X closes it, BISCOTTI_WEB_TV_CURTAIN=1 for it closed at start");
        int icons = 0;
        for (int slot = 0; slot < kBookmarkSlots; ++slot) {
            const auto& bookmark = m_bookmarks.at(slot);
            BookmarkIcon kept;
            if (!bookmark || m_bookIcons.count(bookmark->url) || !m_bookmarks.icon(bookmark->url, kept))
                continue;
            auto icon = std::make_shared<TabIcon>();
            icon->pixels = std::move(kept.pixels);
            icon->width = kept.width;
            icon->height = kept.height;
            m_bookIcons[bookmark->url] = std::move(icon);
            ++icons;
        }
        m_state.book.owner = m_miiName;
        logLine("bookmarks: the book's screen, BISCOTTI_WEB_BOOKMARKS=0 for none; %d of %d slots and %d icons read in %.0f ms%s, %s",
            m_bookmarks.count(), kBookmarkSlots, icons, nowMs() - bookStart, read ? "" : " (no bookmarks.txt)",
            m_state.book.owner.empty() ? "no Mii name, the title says ???" : "the title has the Mii's name");
    } else
        logLine("bookmarks: no book, BISCOTTI_WEB_BOOKMARKS=0");
    stage(StartStage::History);
    const char* historyScreen = getenv("BISCOTTI_WEB_HISTORY_SCREEN");
    m_historyScreen = !historyScreen || strcmp(historyScreen, "0");
    if (m_historyScreen) {
        bool read = m_historyList.load();
        logLine("history: %s, %u pages, the list opens with + in the bookmark book, BISCOTTI_WEB_HISTORY_SCREEN=0 turns it off", read ? "history.txt read" : "no history.txt yet",
            static_cast<unsigned>(m_historyList.entries().size()));
    } else
        logLine("history: off, BISCOTTI_WEB_HISTORY_SCREEN=0");
    stage(StartStage::Settings);
    const char* settingsScreen = getenv("BISCOTTI_WEB_SETTINGS");
    m_settingsScreen = !settingsScreen || strcmp(settingsScreen, "0");
    if (m_settingsScreen) {
        bool read = m_settings.load();
        openLogins();
        const auto& values = m_settings.values();
        applyProxy();
        m_parental = readParentalControls();
        logLine("settings: the console browser's screens, BISCOTTI_WEB_SETTINGS=0 for none; settings.txt %s, search engine %s, proxy %s",
            read ? "read" : "not there", values.engine == SearchEngine::Yahoo ? "Yahoo!" : values.engine == SearchEngine::Google ? "Google" : "not picked (Google)",
            values.proxy.use ? (values.proxy.useAuthentication ? "on with a user" : "on") : "off");
        logLine("settings: parental controls slot %d, data_manage %d, int_setting %d, int_browser %d, PIN %s", m_parental.slot,
            m_parental.dataManageByte, m_parental.internetSettingByte, m_parental.internetBrowserByte, m_parental.pinRead ? "read" : "not read");
    } else {
        logLine("settings: none, BISCOTTI_WEB_SETTINGS=0");
        openLogins();
        applyProxy();
        if (m_extras.parental)
            m_parental = readParentalControls();
    }
    // Once the proxy is set, which the icons' fetches go through.
    if (m_bookScreen)
        startSiteIcons();
    stage(StartStage::AdBlock);
    startAdBlock();
    const char* invert = getenv("BISCOTTI_WEB_DRAG_INVERT");
    bool invertSet = invert && (!strcmp(invert, "1") || !strcmp(invert, "0"));
    m_dragInvert = invertSet ? !strcmp(invert, "1") : m_settingsScreen && m_settings.values().dragInvert;
    logLine("input: a drag %s, from %s; drag.invert in settings.txt or BISCOTTI_WEB_DRAG_INVERT=1|0",
        m_dragInvert ? "moves the content against the finger (inverted)" : "moves the content with the finger",
        invertSet ? "BISCOTTI_WEB_DRAG_INVERT" : m_settingsScreen ? "settings.txt" : "the default");
    const char* edgeGuard = getenv("BISCOTTI_WEB_DRAG_EDGE_GUARD");
    m_edgeGuard = !edgeGuard || strcmp(edgeGuard, "0");
    logLine("input: %s, BISCOTTI_WEB_DRAG_EDGE_GUARD=0 to send every move",
        m_edgeGuard ? "a drag or glide into an end of the page isn't sent to the engine" : "every drag move goes to the engine, even into an end");
    m_gestures = Present::GestureSettings::fromEnvironment();
    char gestures[192];
    m_gestures.describe(gestures, sizeof(gestures));
    logLine("input: gestures: %s", gestures);
    const char* betweenBars = getenv("BISCOTTI_WEB_PAGE_BETWEEN_BARS");
    m_betweenBars = pageBetweenBars(betweenBars);
    m_pageZoom = pageLayoutZoom(m_width, getenv("BISCOTTI_WEB_LAYOUT_WIDTH"));
    logLine("layout: pages laid out %.0f px wide, page zoom %.3f, %.3f GamePad pixels a page pixel at the fit, BISCOTTI_WEB_LAYOUT_WIDTH=0 for %d", m_width / m_pageZoom,
        m_pageZoom, fitZoom(), m_width);
    m_belowTopBar = pageBelowTopBar(getenv("BISCOTTI_WEB_PAGE_BELOW_BAR"));
    logLine("layout: %s", !m_belowTopBar ? "a page under the bars starts at the top of the GamePad, BISCOTTI_WEB_PAGE_BELOW_BAR=0"
            : "a page under the bars starts under the top bar and scrolls up under it, BISCOTTI_WEB_PAGE_BELOW_BAR=0 for at the top");
    placePage();
    const char* indicators = getenv("BISCOTTI_WEB_SCROLL_INDICATORS");
    if ((!indicators || strcmp(indicators, "0")) && m_gestures.indicators) {
        m_indicators = std::make_unique<ScrollIndicators>();
        logLine("scroll: indicators on both screens, %d px thick on the GamePad, held %.0f ms, BISCOTTI_WEB_SCROLL_INDICATORS=0 for none",
            m_indicators->gamePadThickness(), ScrollIndicators::kHold);
    } else
        logLine("scroll: no indicators, BISCOTTI_WEB_SCROLL_INDICATORS=0 or GAMEPAD_SCROLL_INDICATORS=0");
    if (!m_shell) {
        buildShell();
        stage(StartStage::Screen);
    }
    m_bookSwipePx = Present::GestureSettings::integerFrom(getenv("BISCOTTI_WEB_BOOK_SWIPE_PX"), 1, 1000, BookTurn::kSwipe);
    if (m_extras.bookSwipe)
        logLine("bookmarks: a swipe of %d px or more along a page turns it, BISCOTTI_WEB_BOOK_SWIPE_PX=<px>", m_bookSwipePx);
    stage(StartStage::Mii);
    const char* mii = getenv("BISCOTTI_WEB_MII");
    if (!mii || strcmp(mii, "0")) {
        double miiStart = nowMs();
        MiiRead read;
        Image full;
        bool got = readMii(m_mii, read, &full);
        if (got) {
            m_shell->setMii(&m_mii);
            m_shell->setMiiSway(m_extras.miiSway);
            logLine("mii: %s", m_extras.miiSway ? "sways on the toolbar and hops when the book opens" : "still, BISCOTTI_WEB_MII_SWAY=0");
            m_shell->setMiiMotion(m_extras.miiMotion);
            if (m_extras.miiSway)
                logLine("mii: %s", m_extras.miiMotion ? "moves to the open book (35 frames) and back (25 frames) and repeats in it (200 frames), BISCOTTI_WEB_MII_MOTION=0 to cut"
                                                     : "cuts between the toolbar and the book, BISCOTTI_WEB_MII_MOTION=0");
            logLine("mii: slot %d, picture %dx%d from %u bytes in %.0f ms, BISCOTTI_WEB_MII=0 for none", read.slot, m_mii.width, m_mii.height,
                static_cast<unsigned>(read.bytes), nowMs() - miiStart);
            m_shell->setMiiBook(read.favoriteColor);
            logLine("mii: holds a book in favorite color %d%s, closed on the toolbar and open in the bookmark book",
                read.favoriteColor, read.favoriteColor < 0 || read.favoriteColor > 11 ? " (not read, so red)" : "");
            startMii3D(read, full);
        } else
            logLine("mii: slot %d, %s, result 0x%08x, %u bytes, in %.0f ms; no Mii", read.slot, read.failed.c_str(), static_cast<unsigned>(read.result),
                static_cast<unsigned>(read.bytes), nowMs() - miiStart);
    } else
        logLine("mii: none, BISCOTTI_WEB_MII=0");
    if (m_videoControlsOn) {
        m_shell->setPlayer([this](bool tv, std::vector<Quad>& quads) {
            m_player->emit(tv, quads, tv ? m_width : kGamePadWidth, tv ? m_height : kGamePadHeight);
        });
    }
    bool controlsOver = m_videoControlsOn && !m_controlsWithPage;
    if (m_extras.touchMark)
        m_touchMark = std::make_unique<TvTouchMark>();
    if (m_extras.ripples)
        m_ripples = std::make_unique<TouchRipple>();
    if (m_extras.controlRipples)
        m_controlRipples = std::make_unique<TouchRipple>(TouchRipple::Size::Control);
    logLine("touch: %s", m_controlRipples ? "a tap on a button of the GamePad's own puts the small ripple there" : "no ripple on the buttons, BISCOTTI_WEB_CONTROL_RIPPLES=0");
    if (m_extras.apdNotice)
        m_apdNotice = std::make_unique<ApdNotice>();
    if (m_extras.homeNix && m_loadScreen)
        m_homeNix = std::make_unique<HomeNixPane>();
    if (m_extras.loupe && m_extras.tiltScroll && m_stockInput)
        m_loupe = std::make_unique<LoupePane>();
    logLine("loupe: %s", m_loupe ? "LoupeFrame and the rails while tilt scrolling, the tipping GamePad on the TV for its first 3 s" : "off, BISCOTTI_WEB_LOUPE=0 or no tilt scrolling");
    if (m_extras.manual && m_extras.manualChrome && !manualPage.empty()) {
        m_manual = std::make_unique<ManualScreen>();
        m_manual->setHeadings(manualHeadings(manualPage));
        m_manualAddress = builtinAddress(kManualURL);
    }
    logLine("manual chrome: %s", m_manual ? "ToolbarMnl, Contents and the TV's key guide while the manual is up" : "off, BISCOTTI_WEB_MANUAL_CHROME=0, BISCOTTI_WEB_MANUAL=0 or no manual.html");
    if (m_manual)
        logLine("manual chrome: %d headings in Contents", static_cast<int>(m_manual->headings().size()));
    if (m_loadScreen || m_apdNotice || m_loupe || m_manual) {
        m_shell->setTvCover([this](std::vector<Quad>& quads) {
            if (m_manual)
                m_manual->emitTv(quads, m_width / 2.0f, m_height / 2.0f, nowMs());
            if (m_loupe)
                m_loupe->emitTv(quads, m_width / 2.0f, m_height / 2.0f, nowMs());
            if (m_loadScreen)
                emitLoadScreen(quads);
            if (m_apdNotice)
                m_apdNotice->emit(quads, m_width / 2.0f, m_height / 2.0f, nowMs());
            if (m_homeNix)
                m_homeNix->emit(quads, m_width / 2.0f, m_height / 2.0f, nowMs());
        });
    }
    m_shell->setStockDropdown(m_extras.dropdown);
    logLine("list: %s", m_extras.dropdown ? "a select opens the browser's DropdownList, BISCOTTI_WEB_DROPDOWN=0 for Biscotti Web's own" : "Biscotti Web's own, BISCOTTI_WEB_DROPDOWN=0");
    if (m_extras.holdMenu) {
        m_holdMenu = std::make_unique<HoldMenu>();
        m_holdMenu->setStateMotion(m_extras.stateMotion);
    }
    if (m_extras.holdMenu && m_extras.imageViewer) {
        m_viewer = std::make_unique<ImageViewerScreen>();
        m_viewer->allowDisplay(m_extras.imageDisplay);
        m_viewer->setStateMotion(m_extras.stateMotion);
    }
    logLine("hold menu: %s, %.0f ms within %d px, image preview %s", m_holdMenu ? "on" : "off, BISCOTTI_WEB_HOLD_MENU=0", m_longPress.holdMs(), m_tapSlop,
        m_viewer ? (m_extras.imageDisplay ? "on, its Display button sends the picture to the TV alone" : "on, BISCOTTI_WEB_IMAGE_DISPLAY=0") : "off");
    if (m_holdMenu && m_extras.textSelect) {
        m_selectionBar = std::make_unique<SelectionBar>();
        m_selectionBar->setStateMotion(m_extras.stateMotion);
    }
    logLine("text select: %s", m_selectionBar ? "touch and hold a word, slide for more, Copy and Search on the GamePad" : m_holdMenu ? "off, BISCOTTI_WEB_TEXT_SELECT=0" : "off with the hold menu");
    m_doubleTapOn = m_extras.doubleTap;
    const char* startZoom = getenv("BISCOTTI_WEB_START_PAGE_ZOOM");
    m_startPageZoom = StartPageZoom(startZoom && !strcmp(startZoom, "1"));
    m_startPageFit = startPageFits(getenv("BISCOTTI_WEB_START_PAGE_FIT"));
    logLine("start page fit: %s", m_startPageFit ? "the start page lays out at zoom 1 so it fills the screen" : "off, BISCOTTI_WEB_START_PAGE_FIT=0, it takes the layout zoom");
    logLine("start page zoom: %s", m_startPageZoom.allowed() ? "on, BISCOTTI_WEB_START_PAGE_ZOOM=1" : "off, the start page stays at its scale");
    logLine("double tap: %s", m_doubleTapOn ? "zooms to the block under it and back" : "off, BISCOTTI_WEB_DOUBLE_TAP=0");
    if (m_extras.focusFrame)
        m_focusFrame = std::make_unique<FocusFrame>();
    logLine("focus frame: %s", m_focusFrame ? "around what the D-pad focuses" : "off, BISCOTTI_WEB_FOCUS_FRAME=0");
    if (m_extras.linkShade)
        m_linkShade = std::make_unique<LinkShade>();
    logLine("link shade: %s", m_linkShade ? "under the link a finger is on, until it lifts" : "off, BISCOTTI_WEB_LINK_SHADE=0");
    if (m_extras.selectFrame) {
        m_selectFrame = std::make_unique<SelectFrame>();
        m_selectFrame->setShimmer(m_layer->secondMaps());
    }
    logLine("select frame: %s%s", m_selectFrame ? "around the control a finger is on, on the GamePad" : "off, BISCOTTI_WEB_SELECT_FRAME=0",
        m_selectFrame && m_layer->secondMaps() ? ", with its turning shimmer" : "");
    if (m_extras.pageShadow)
        m_pageShadow = std::make_unique<PageShadow>();
    logLine("page shadow: %s", m_pageShadow ? "around the page on both screens where it leaves an edge" : "off, BISCOTTI_WEB_PAGE_SHADOW=0");
    setPremultipliedIcons(m_extras.premultipliedIcons);
    logLine("spare panes: page icons %s", m_extras.premultipliedIcons ? "premultiplied, P_PremultipliedAlpha's blend" : "straight, BISCOTTI_WEB_PREMULTIPLIED=0");
    if (m_extras.find && m_stockInput) {
        m_findBar = std::make_unique<SelectionBar>();
        m_findBar->setStateMotion(m_extras.stateMotion);
        m_findBar->setLabels(ownText("Own_Find_PreviousBtn"), ownText("Own_Find_NextBtn"));
    }
    logLine("tilt scroll: %s", m_extras.tiltScroll && m_stockInput ? "ZL and ZR together start and end scrolling by tilting the GamePad, BISCOTTI_WEB_TILT_SCROLL=0 for tabs and Find" : "off");
    logLine("find: %s", m_findBar ? (m_extras.tiltScroll ? "a hold on an empty spot asks for a term, ZL and ZR are tilt scrolling's, Previous and Next on the GamePad" : "ZL and ZR together ask for a term, Previous and Next on the GamePad") : "off, BISCOTTI_WEB_FIND=0 or no BISCOTTI_WEB_STOCK_INPUT");
    if (m_extras.inlineEdit && m_extras.keyboardOnly && m_extras.liveTyping)
        m_inlineEdit = std::make_unique<InlineEdit>();
    logLine("inline edit: %s", m_inlineEdit ? "Copy and Paste over the keys while a page field is edited in place" : "off, BISCOTTI_WEB_INLINE_EDIT=0 or no keys alone");
    if (m_extras.miiTips)
        m_tips = std::make_unique<MiiTipsPane>();
    logLine("tips: %s", m_tips ? "the Mii's balloon by the toolbar, a tip on each of the first 20 starts and greetings after" : "off, BISCOTTI_WEB_MII_TIPS=0");
    if (m_holdMenu || m_findBar || m_inlineEdit || m_controlRipples || m_loupe || m_tips || m_manual) {
        m_shell->setGamePadCover([this](std::vector<Quad>& quads) {
            double now = nowMs();
            if (m_manual)
                m_manual->emitGamePad(quads, now);
            if (m_loupe)
                m_loupe->emitGamePad(quads, kGamePadWidth / 2.0f, kGamePadHeight / 2.0f, now);
            if (m_viewer)
                m_viewer->emit(quads, now);
            if (m_holdMenu)
                m_holdMenu->emit(quads, now);
            if (m_selectionBar)
                m_selectionBar->emit(quads, now);
            if (m_findBar)
                m_findBar->emit(quads, now);
            if (m_inlineEdit)
                m_inlineEdit->emit(quads, now);
            if (m_tips)
                m_tips->emit(quads, kGamePadWidth / 2.0f, kGamePadHeight / 2.0f, now);
            if (m_controlRipples)
                m_controlRipples->emit(false, quads, now);
        });
    }
    if (m_extras.sounds) {
        m_sounds = std::make_unique<UiSounds>();
        std::string why;
        if (m_sounds->load(*look, why, m_extras.soundTail)) {
            logLine("sounds: %d of the browser's sounds, %u KB, on two voices of their own%s", m_sounds->count(), static_cast<unsigned>(m_sounds->bytes() / 1024),
                m_extras.soundTail ? ", zeros and a fade after each one" : ", BISCOTTI_WEB_SOUND_TAIL=0");
            if (!m_sounds->traceStart().empty())
                logLine("sounds trace: %s", m_sounds->traceStart().c_str());
        } else {
            logLine("sounds: none, %s", why.c_str());
            m_sounds.reset();
        }
    } else
        logLine("sounds: off, BISCOTTI_WEB_SOUNDS=0");
    // Everything in it is copied or up on the screen by now.
    look.reset();
    if (controlsOver || m_indicators || m_touchMark || m_ripples || m_focusFrame || m_linkShade || m_selectFrame || m_pageShadow) {
        m_shell->setPageOverlay([this, controlsOver](bool tv, std::vector<Quad>& quads) {
            if (m_pageShadow) {
                auto rect = m_screen.pageRect(tv);
                int screenWidth = tv ? m_width : kGamePadWidth;
                int screenHeight = tv ? m_height : kGamePadHeight;
                m_pageShadow->emit(quads, tv, { rect.x, rect.y, rect.width, rect.height }, m_width, m_height, screenWidth, screenHeight);
            }
            if (m_focusFrame) {
                auto rect = m_screen.pageRect(tv);
                m_focusFrame->emit(quads, { rect.x, rect.y, rect.width, rect.height }, m_width, m_height, nowMs());
            }
            if (m_linkShade) {
                auto rect = m_screen.pageRect(tv);
                m_linkShade->emit(quads, { rect.x, rect.y, rect.width, rect.height }, m_width, m_height, nowMs());
            }
            if (!tv && m_selectFrame) {
                auto rect = m_screen.pageRect(false);
                m_selectFrame->emit(quads, { rect.x, rect.y, rect.width, rect.height }, m_width, m_height, nowMs());
            }
            if (controlsOver)
                m_videoControls->emit(quads, m_videoControlsAt[tv], m_width, m_height);
            if (tv && m_touchMark)
                m_touchMark->emit(quads, nowMs());
            if (m_ripples)
                m_ripples->emit(tv, quads, nowMs());
            if (m_indicators && m_indicators->visible()) {
                double start = nowMs();
                auto rect = m_screen.pageRect(tv);
                m_indicators->emit(tv, { rect.x, rect.y, rect.width, rect.height }, quads);
                m_indicatorTime += nowMs() - start;
                ++m_indicatorDraws;
            }
        });
    }
    // The remotes point at the page like a finger: A clicks through clickPage's path, a drag with A
    // scrolls through scrollPage's, and the buttons are the GamePad's in every screen.
    m_remotes.start("biscottiweb", Present::IdleScreen::shared());
    m_remotes.setClicksToPage(false);
    redraw();
    stage(StartStage::Tabs);
    switch (launchGate(m_extras.parental, m_parental.internetBrowser, m_parental.pinRead)) {
    case LaunchGate::Open:
        if (!m_extras.parental)
            logLine("parental: the browser restriction isn't checked, BISCOTTI_WEB_PARENTAL=0");
        startTabs();
        break;
    case LaunchGate::AskPin:
        // The start page is all that loads until the PIN is right.
        logLine("parental: the browser is restricted, asking for the PIN, BISCOTTI_WEB_PARENTAL=0 for no check");
        m_launchLocked = true;
        load(openTab(), startPage());
        launchGateAsk();
        break;
    case LaunchGate::Blocked:
        logLine("parental: the browser is restricted and there's no PIN to lift it, closing");
        m_launchLocked = true;
        load(openTab(), startPage());
        launchBlocked();
        break;
    }
    // The first page's wait counts from here, not from the first draw.
    if (m_loadScreen)
        m_loadScreen->rearm(nowMs());
    stage(StartStage::Loop);
    if (!stages.screenFirst())
        logLine("startup: the load screen came after a stage that takes long, BISCOTTI_WEB_EARLY_SCREEN=1");
    bool clean = runLoop();
    m_nfc.finalize();
    saveTabs(true);
    if (m_runMarked) {
        if (endRun(kDataDir, clean, [](const std::string& path) { wiiu_writer_remove(path.c_str()); }))
            logLine("run: marker removed");
        else
            logLine("run: marker kept after a fatal exit, the next start opens the start page");
    }
    // The pages go first, while every Page their last callbacks can reach is still there. Quitting
    // keeps them from opening more.
    // Image Preview's page is a Tab too.
    if (m_viewer)
        m_viewer->close();
    for (size_t index = 0; index < m_pages.size(); ++index)
        m_pages[index]->tab.reset();
    m_pages.clear();
    if (m_mii3d) {
        m_shell->setMiiFigure({ }, nullptr);
        m_mii3d.reset();
    }
    m_shell.reset();
    m_layer.reset();
    // The main thread took the players' pictures off the screen before it asked this thread to
    // finish, and elements the collector hasn't gotten to yet let go of theirs here.
    if (m_elementPlayers) {
        Biscotti::setElementPlayers(nullptr);
        m_videoSource = nullptr;
        m_elementPlayers.reset();
    }
    // The icon and ad list fetches and the UI sounds' voices go while the network and AX are still up.
    *m_iconsStop = true;
    m_suggestFetcher.reset();
    m_siteIcons.reset();
    m_adLists.reset();
    m_sounds.reset();
    // A list still being read answers while shutdown() runs, and finds it's off.
    m_adBlockOn = false;
    Biscotti::shutdown();
}

// The console browser's form control art and user style sheet, as Look read them. Copies in the SD
// card's browser folder take their place when they're there.
void Session::applyLook(const Look& look, const std::vector<uint8_t>& skin, const std::string& skinFrom)
{
    logLine("Skin.dat from %s: %s", skinFrom.c_str(), Biscotti::setFormControlSkin(skin).c_str());
    std::string from;
    std::string css = look.userCss(std::string(kDataDir) + "/browser", from);
    if (!css.empty()) {
        Biscotti::setUserStyleSheet(css);
        logLine("UserCss.dat from %s: under every page", from.c_str());
    } else
        logLine("UserCss.dat from %s: none under the pages", from.c_str());
}

Biscotti::ViewClient Session::viewClient(Page& page)
{
    Biscotti::ViewClient client;
    Page* p = &page;
    // A title can carry what the page was asked for, like a search's terms or a token, so one that's
    // an address goes in cut like the others, and any other only as its length.
    client.titleChanged = [this, p](const std::string& pageTitle) {
        std::string title = cutText(pageTitle, kPageTitleBytes);
        // A page that sets the title it has, as a ticking one does, changes nothing.
        if (title == p->title)
            return;
        if (title.find("://") != std::string::npos && title.find(' ') == std::string::npos)
            logPage(*p, "title %s", forLog(title).c_str());
        else if (!title.empty())
            logPage(*p, "title of %u characters", static_cast<unsigned>(characters(title)));
        p->title = title;
        m_tabsClock.changed();
        redraw();
    };
    client.urlChanged = [this, p](const std::string& url) {
        // A page that puts its address back as it is, as some do while they scroll, changes nothing.
        if (url == p->address)
            return;
        if (url != p->loggedURL) {
            p->loggedURL = url;
            logPage(*p, "at %s", forLog(url).c_str());
        }
        // A start page favorite puts #favorite-<slot> on the page's own entry first.
        if (int slot = startFavoriteTap(url, isStartPage(url), p->address, isStartPage(p->address)); slot >= 0)
            m_openFavorite = slot;
        if (testPagesTap(url, p->address))
            m_openTestPages = true;
        if (startManualTap(url, isStartPage(url), p->address, isStartPage(p->address)))
            m_openManual = true;
        // A new document starts under the top bar again, and a fragment or pushState keeps where it is.
        if (newDocument(p->loading, url, p->address)) {
            p->topDrop = kTopBarHeight;
            p->bottomLift = 0;
            if (m_flingPage == p->id)
                m_flingX = m_flingY = 0;
            p->resetZoom = true;
        }
        p->address = url;
        followPageZoom(*p, url);
        m_tabsClock.changed();
        redraw();
    };
    client.loadStarted = [this, p] {
        p->loadStart = nowMs();
        ++p->loads;
        p->memoryAsked = false;
        p->playReleased = false;
        m_playerPolicy.forgetPlayerElements();
        if (m_sitePicksDone.size() > kSitePicksDoneMax)
            m_sitePicksDone.clear();
        startPageProfile(p->id, profiledAddress());
        p->consoleLines = 0;
        m_release.loadStarted(p->id, heapInUse());
        if (m_tapOnField == p)
            m_tapOnField = nullptr;
        logPage(*p, "loading");
        // The field the keyboard is up for is going with the old page.
        if (m_keyboard == Keyboard::Field && m_keyboardPage == p)
            dropKeyboard("load");
        p->loading = true;
        p->progress = 0;
        redraw();
    };
    client.loadFinished = [this, p] {
        // The page's host and its count, to adblock-log.txt only, never the log.
        if (m_adBlockOn) {
            m_adBlockLog.add(nowMs() / 1000, p->address, p->tab->view().blockedRequests());
            std::string text = m_adBlockLog.text();
            wiiu_writer_save((userData() + "/adblock-log.txt").c_str(), text.data(), text.size());
        }
        if (p->loadStart > 0) {
            double took = nowMs() - p->loadStart;
            logPage(*p, "loaded in %.0f ms, heap %.1f MiB", took, heapInUse());
            // A slow load names what it waited on.
            if (took > kSlowLoadMs) {
                for (auto& line : p->tab->view().slowLoadReport())
                    logPage(*p, "slow load: %s", line.c_str());
            }
        } else
            logPage(*p, "loaded");
        p->loadStart = 0;
        p->loading = false;
        p->progress = 1;
        // Leaving a heavy page keeps it in the back/forward cache, so the next page's load drops it.
        if (double left = 0; m_release.loadFinished(p->id, left)) {
            double before = heapInUse();
            Biscotti::releaseCachedPages();
            m_release.released(heapInUse());
            logLine("memory: left a page at %.1f MiB, over %d MiB, so the cached pages went: %.1f MiB in use before, %.1f after (BISCOTTI_WEB_RELEASE_MIB=0 keeps them)",
                left, m_releaseMiB, before, heapInUse());
        }
        if (m_loadScreen)
            m_loadScreen->ready(nowMs());
        recordHistory(*p);
        checkCookieJar(*p);
        redraw();
    };
    client.consoleMessage = [this, p](const std::string& source, unsigned line, const std::string& message) {
        if (StartPageSounds::isSoundLine(message)) {
            if (isStartPage(p->address) && m_extras.uiSoundsExtra && m_sounds)
                startPageSound(m_startSounds.handle(message));
            return;
        }
        ++p->consoleLines;
        if (p->consoleLines == kConsoleLinesPerLoad + 1)
            logPage(*p, "console: more lines this load, left out");
        if (p->consoleLines > kConsoleLinesPerLoad)
            return;
        std::string printed = cutAddresses(message);
        if (source.empty())
            logPage(*p, "console: %s", printed.c_str());
        else
            logPage(*p, "console %s:%u: %s", forLog(source).c_str(), line, printed.c_str());
    };
    client.alert = [this, p](const std::string& message) {
        if (!pageDialogShows(*p))
            return;
        ask(fromPage(*p, message), { stockText("Dialog_Ok") }, stockText("Dialog_JavaScriptTitle"));
    };
    client.textFieldFocused = [this, p](const Biscotti::TextField& field) {
        m_tapFocus.focused();
        fieldFocused(*p, field);
    };
    // clickPage already brings the keyboard back for a tap on the field that kept focus, so the
    // engine's own report of it is left unused.
    client.textFieldTapped = [](const Biscotti::TextField&) { };
    // A blur in the middle of a tap's click waits for the click, so the page's click lands first.
    client.textFieldBlurred = [this, p] {
        if (m_keyboard == Keyboard::Field && m_keyboardPage == p && !(m_extras.suggestRoom && m_tapFocus.blurred()))
            dropKeyboard("blur");
    };
    return client;
}

Biscotti::TabClient Session::tabClient(Page& page)
{
    Biscotti::TabClient client;
    Page* p = &page;
    // The page's own Fullscreen API: its element fills the view the way WebCore lays it out, and
    // B takes it out.
    client.fullscreenChanged = [this, p](bool on) {
        Biscotti::FullscreenElement element;
        bool shown = on && p->tab && p->tab->fullscreenElement(element);
        logPage(*p, "element fullscreen %s%s", on ? "on" : "off", shown && element.media ? " around a video" : "");
        redraw();
    };
    client.historyChanged = [this, p] {
        if (!p->tab)
            return;
        p->canGoBack = p->tab->canGoBack();
        p->canGoForward = p->tab->canGoForward();
        redraw();
    };
    client.progress = [this, p](double progress) {
        // The bars' fill runs 100 frames from empty to full, so a step under a frame shows nothing.
        // BISCOTTI_WEB_PROGRESS_STEPS=0 draws every twentieth.
        if (progress > 0 && progress < 1 && std::fabs(progress - p->progress) < (m_extras.progressSteps ? 0.01 : 0.05))
            return;
        p->progress = progress;
        redraw();
    };
    client.securityChanged = [this, p](Biscotti::Security security) {
        logPage(*p, "security: %s", securityText(security));
        p->security = security;
        redraw();
    };
    // The engine only fetches icons for a tab that takes them here.
    client.iconChanged = [this, p](const uint32_t* pixels, int width, int height) {
        if (width <= 0 || height <= 0)
            return;
        // A big one is kept smaller, since it's only ever drawn small.
        SiteIcon kept;
        if (width > kMostIconAcross || height > kMostIconAcross) {
            shrinkIcon(pixels, width, height, kMostIconAcross, kept);
            pixels = kept.pixels.data();
            width = kept.width;
            height = kept.height;
        }
        auto icon = std::make_shared<TabIcon>();
        icon->pixels.assign(pixels, pixels + width * height);
        icon->width = width;
        icon->height = height;
        p->icon = std::move(icon);
        // A bookmark's page brings its icon along when the book has none kept for it.
        if (m_extras.siteIcons && m_bookmarks.find(p->address) >= 0 && !m_bookIcons.count(p->address))
            keepBookIcon(p->address, pixels, width, height);
        redraw();
    };
    client.certificateRejected = [this, p](const std::string& url, const std::string& host, const Biscotti::Certificate& certificate) {
        logPage(*p, "certificate for %s turned down, error %d %s, issued to %s by %s", host.c_str(), certificate.error,
            certificate.errorText.c_str(), certificate.subject.c_str(), certificate.issuer.c_str());
        DialogForm form;
        if (m_extras.infoDialogs) {
            form = certificateErrorForm(certificateFacts(certificate));
            logPage(*p, "certificate dialog up, %u rows", static_cast<unsigned>(form.rows.size()));
        }
        askLater(form.active() ? std::string(" ") : fromPage(*p, stockText("ErrorMessage_Ssl_CommonAsk")),
            { stockText("Dialog_CancelBtn"), stockText("Dialog_PermitBtn") },
            [this, id = p->id, url, host](int answer) {
                Page* page = pageById(id);
                if (page)
                    logPage(*page, "certificate for %s %s", host.c_str(), answer == 1 ? "allowed" : "turned down, the page stays");
                if (answer != 1 || !page)
                    return;
                page->tab->allowCertificate(host);
                load(*page, url);
            },
            stockText("PageInfo_DialogTitle"), std::move(form));
    };
    client.pageFailed = [this, p](const std::string& url, const std::string& error, int curlError) {
        logPage(*p, "failed %s: %s (curl %d)", forLog(url).c_str(), error.c_str(), curlError);
        m_release.loadFailed(p->id);
        if (m_loadScreen)
            m_loadScreen->ready(nowMs());
        p->failedURL = url;
        p->failedError = error;
        p->failedCurlError = curlError;
    };
    if (m_extras.httpErrors) {
        client.httpErrorEmpty = [this, p](const std::string& url, int status) {
            logPage(*p, "empty answer %d from %s", status, forLog(url).c_str());
            m_release.loadFailed(p->id);
            if (m_loadScreen)
                m_loadScreen->ready(nowMs());
            p->failedURL = url;
            p->failedStatus = status;
        };
    }
    // A new tab, which comes up once the loop gets to it. A request with no tap or key behind it,
    // from a tab that isn't showing or with every tab in use gets no window.
    client.newWindowFor = [this, p](const std::string& url, bool gesture, bool askerVisible) -> Biscotti::Tab* {
        if (m_quitting)
            return nullptr;
        if (!m_extras.popupRules) {
            logPage(*p, "new window %s", forLog(url).c_str());
            if (m_pages.size() < kMaxTabs) {
                Page& opened = openTab();
                m_switchTo = indexOf(&opened);
                m_announceSwitch = true;
                return opened.tab.get();
            }
            if (!url.compare(0, 5, "data:"))
                logPage(*p, "every tab is in use, so the data: URL isn't opened");
            else
                m_pendingLoads.push_back({ p->id, url });
            return nullptr;
        }
        auto verdict = windowVerdict(gesture, askerVisible, static_cast<int>(m_pages.size()), static_cast<int>(kMaxTabs));
        logPage(*p, "window request %s: %s", forLog(url).c_str(), windowVerdictName(verdict));
        if (windowNotice(verdict)) {
            if (m_extras.uiSoundsExtra)
                sound(Sound::Refused);
            askLater(ownText("Own_Tab_TooMany"), { stockText("Dialog_Ok") }, nullptr);
        }
        if (verdict != WindowVerdict::Open)
            return nullptr;
        Page& opened = openTab();
        m_switchTo = indexOf(&opened);
        m_announceSwitch = true;
        return opened.tab.get();
    };
    if (m_extras.windowClose) {
        client.windowClosed = [this, p] {
            if (m_windowCloses.request(p->id))
                logPage(*p, "page closed its window");
        };
    }
    client.confirm = [this, p](const std::string& message) {
        if (!pageDialogShows(*p))
            return false;
        return ask(fromPage(*p, message), { stockText("Dialog_CancelBtn"), stockText("Dialog_Ok") }, stockText("Dialog_JavaScriptTitle")) == 1;
    };
    if (m_extras.leaveSite) {
        client.leaveSite = [this, p](const std::string& message) {
            if (m_quitting)
                return true;
            bool leave = ask(fromPage(*p, message.empty() ? ownText("Own_Dialog_LeavePage") : message), { ownText("Own_Dialog_StayBtn"), ownText("Own_Dialog_LeaveBtn") }, ownText("Own_Dialog_LeaveTitle")) == 1;
            logPage(*p, "leave-site: %s", leave ? "Leave" : "Stay");
            return leave;
        };
    }
    client.prompt = [this, p](const std::string& message, const std::string& defaultText, std::string& result) {
        if (!pageDialogShows(*p))
            return false;
        return askText(fromPage(*p, message), firstCharacters(defaultText, kPageDialogBytes), result);
    };
    // Cancel stops the script. Quitting does too, so it can't hold the app open.
    client.scriptRunningLong = [this, p] {
        return m_quitting
            || ask(fromPage(*p, stockText("Dialog_JavaScriptTimeout")), { stockText("Dialog_CancelBtn"), stockText("Dialog_JavaScriptContinueBtn") }) == 0;
    };
    client.authenticationRequested = [this, p](const std::string& host, const std::string& realm, bool proxy) {
        if (m_extras.authDialog) {
            askAuth(*p, host, realm, proxy);
            return;
        }
        showKeyboard(Keyboard::User, "", stockText("Keyboard_UserNameGuide"));
        m_keyboardPage = p;
    };
    client.formResubmissionRequested = [this, p] {
        askLater(fromPage(*p, stockText("Dialog_ResubmittingForm")), { stockText("Dialog_CancelBtn"), stockText("Dialog_ResubmitBtn") }, [this, id = p->id](int answer) {
            if (Page* page = pageById(id))
                page->tab->resubmitForm(answer == 1);
        });
    };
    // A list goes up for the tab showing. One from any other tab, which gets no taps, is closed
    // again once the loop gets to it, and switchTab closes one that's up.
    client.popupOpened = [this, p](const Biscotti::Popup& popup) {
        if (p == &current())
            openList(popup);
        else
            p->closePopup = true;
    };
    client.popupClosed = [this, p] {
        if (p != &current())
            return;
        m_state.list.clear();
        redraw();
    };
    client.fileChooserRefusedFor = [this, p](const std::string& accept) {
        logPage(*p, "file chooser refused, no uploads, takes %s", accept.empty() ? "any file" : forLog(accept).c_str());
        askLater(errorCodeText(1211) + "\n\n" + stockText("ErrorMessage_Brs_CannotUpload") + fileTypeLine(accept), { stockText("Dialog_Ok") }, nullptr);
    };
    client.downloadRefusedFor = [this, p](const std::string& url, const std::string& mimeType) {
        logPage(*p, "download refused: %s (%s)", forLog(url).c_str(), mimeType.empty() ? "no type" : forLog(mimeType).c_str());
        askLater(errorCodeText(1209) + "\n\n" + stockText("ErrorMessage_Brs_CannotMimeType") + fileTypeLine(mimeType), { stockText("Dialog_Ok") }, nullptr);
    };
    if (m_extras.savedLogins) {
        client.loginFormFocused = [this, p](const std::string& origin) {
            loginFormFocused(*p, origin);
        };
        client.loginSubmitted = [this, p](const std::string& origin, const std::string& user, const std::string& password) {
            loginSubmitted(*p, origin, user, password);
        };
    }
    // The page stays as it was.
    client.pdfRefused = [this, p](const std::string& url) {
        logPage(*p, "PDF not shown: %s", forLog(url).c_str());
        askLater(errorCodeText(302) + "\n\n" + stockText("ErrorMessage_PDF_Viewer_NotAvailable"), { stockText("Dialog_Ok") }, nullptr);
    };
    return client;
}

// An exception that gets out of the loop says so in the console's words and closes the browser,
// the tabs saved on the way out.
bool Session::runLoop()
{
    // Copied inside the catch, since what() dies with the exception, and into a fixed buffer so a
    // bad_alloc doesn't need memory to be reported.
    char what[200] = "not a std::exception";
    try {
        loop();
        return true;
    } catch (const std::exception& error) {
        snprintf(what, sizeof(what), "%s", error.what());
    } catch (...) {
    }
    logLine("fatal: an exception left the loop: %s", what);
    if (m_extras.fatalDialog) {
        try {
            ask(stockText("ErrorMessage_Shutdown"), { stockText("Dialog_Ok") });
        } catch (...) {
        }
    }
    m_quitting = true;
    SYSLaunchMenu();
    return false;
}

void Session::loop()
{
    // A pass that takes longer than HEARTBEAT_ENGINE_STALL_MS gets a record in log.txt.
    m_pulse = Present::Heartbeat::watch("Engine", Present::Heartbeat::engineStallMs());
    while (!m_quitting) {
        ++m_turns;
        m_pulse.beat();
        double start = nowMs();
        if (pageProfile.active && start - pageProfile.startedAt >= pageProfile.settings.seconds * 1000.0)
            finishPageProfile(profiledAddress());
        if (m_switchTo >= 0) {
            switchTab(std::exchange(m_switchTo, -1));
            // A tab a page opened by itself shows the strip for a moment.
            if (std::exchange(m_announceSwitch, false)) {
                m_state.tabStrip = true;
                m_stripCloseAt = m_extras.stripHold ? 0 : start + kStripShown;
                logLine("tabs: a page opened tab %u, the strip %s", static_cast<unsigned>(m_current + 1),
                    m_extras.stripHold ? "stays up until a tap on the page" : "shows for 2 s");
                redraw();
            }
        }
        // After the page's script that called window.close() has returned, so its unload runs with
        // the tab going and not under the call.
        for (int id : m_windowCloses.take()) {
            Page* page = pageById(id);
            if (!page)
                continue;
            if (m_player->isOpen() && m_playerPage == id)
                closePlayer("its page closed its window", false);
            closeTab(indexOf(page), false);
        }
        if (m_balloonSince >= 0 && !balloonUp(start, m_balloonSince)) {
            m_balloonSince = -1;
            m_state.balloon.clear();
            logLine("balloon: down after its time");
            redraw();
        }
        if (m_stripCloseAt > 0 && start >= m_stripCloseAt) {
            m_stripCloseAt = 0;
            m_state.tabStrip = false;
            redraw();
        }
        saveTabs(false);
        runSuggestions();
        runAdLists();
        checkResetDone();
        checkLoginsDeleted();
        checkSettingsSaved();
        checkLoginsSaved();
        checkBookmarksSaved();
        checkAccount();
        readInput();
        keyboardAnswers();
        liveTyping();
        // Enter goes a loop after typed text, once the page has had the text.
        if (m_pressEnter) {
            m_pressEnter = false;
            if (Page* page = pageById(m_pressEnterPage)) {
                page->tab->view().enterForOk();
            }
        }
        // By index, since a load can open a tab.
        for (size_t index = 0; index < m_pages.size(); ++index) {
            Page& page = *m_pages[index];
            if (std::exchange(page.resetZoom, false) && page.zoom > 0)
                resetZoom(page);
        }
        for (auto& pending : std::exchange(m_pendingLoads, { })) {
            if (Page* page = pageById(pending.page))
                load(*page, pending.url);
        }

        Biscotti::iterate();

        if (const char* why = std::exchange(m_releaseFor, nullptr)) {
            double before = heapInUse();
            Biscotti::releaseCachedPages();
            logLine("memory: %s, so the cached pages went: %.1f MiB in use before, %.1f after (BISCOTTI_WEB_RELEASE_MIB=0 keeps them)", why, before, heapInUse());
        }

        // The console browser's question when a page is too big for memory, over the page whose script
        // the engine stopped, or the one that's up when it names none. A YouTube watch page is offered
        // its video on the embed page, which keeps the watch page behind it for Back.
        if (memoryRanOut.exchange(false)) {
            std::vector<PageStop> stops;
            for (auto& candidate : m_pages)
                stops.push_back({ candidate->id, candidate->tab->view().stoppedScript() });
            MemoryAsk ask = memoryAsk(stops, current().id);
            Page* asked = pageById(ask.page);
            Page& page = asked ? *asked : current();
            bool again = std::exchange(page.memoryAsked, true);
            logPage(page, "%s", memoryAskLog(ask, again));
            if (!again) {
                std::string embed = youTubeEmbedAddress(page.address);
                if (!embed.empty())
                    logPage(page, "a YouTube watch page, the question offers its video alone on %s", forLog(embed).c_str());
                askLater(fromPage(page, memoryAskText(ask, !embed.empty())), memoryAskButtons(!embed.empty()), [this, id = page.id, embed](int answer) {
                    Page* stopped = pageById(id);
                    if (!stopped || answer != 1)
                        return;
                    if (embed.empty())
                        stopped->tab->reload();
                    else
                        openLighterYouTube(*stopped, embed);
                });
            }
        }

        for (size_t index = 0; index < m_pages.size(); ++index) {
            Page& page = *m_pages[index];
            if (std::exchange(page.closePopup, false))
                page.tab->choosePopupItem(-1);
            if (!page.failedURL.empty()) {
                auto url = std::exchange(page.failedURL, { });
                auto error = std::exchange(page.failedError, { });
                int status = std::exchange(page.failedStatus, 0);
                int curlError = std::exchange(page.failedCurlError, 0);
                auto shown = status ? LoadError { 1000 + status, kCannotShowPage } : loadError(curlError, error);
                // A failure curl had with the network link down gets the stock browser's text for it.
                bool linkDown = curlError && !status && !Biscotti::linkUp();
                if (linkDown)
                    shown.label = kNoNetwork;
                logPage(page, "error page 112-%04d for %s%s", shown.code, forLog(url).c_str(), linkDown ? ", no network" : "");
                page.tab->view().loadErrorPage(errorPage(shown), url);
                if (m_extras.netNotice && (shown.code == 1006 || shown.code == 1007)) {
                    bool connected = consoleConnected();
                    if (noNetworkNotice(shown.code, connected, m_netNoticeShown)) {
                        logLine("net: the console has no connection, the notice asks for one in System Settings");
                        askLater(stockText("Epub_Dialog_NetworkNotAvailable"), { stockText("Dialog_Ok") }, nullptr);
                    }
                }
                if (&page == &current()) {
                    sound(Sound::Error);
                    rumble(RumbleKind::Error);
                }
            }
        }
        // HOME takes the video's screen, so the full-screen player closes with the video paused
        // behind it.
        if (homeReleased.exchange(false) && m_player->isOpen())
            closePlayer("HOME took the foreground", true);
        if (foregroundBack.exchange(false) && m_extras.foregroundEvent && !m_pages.empty()) {
            logLine("foreground: back from the HOME Menu, WiiUForeground fires on the page");
            current().tab->view().runJavaScript(foregroundScript());
        }
        if (m_videoControlsOn && !m_controlsWithPage)
            runVideoControls();
        paint();
        runIndicators();
        runKeyboardLift();
        followPageDrop();
        runTouchMark();
        runRipples();
        runLoupe();
        runTips();
        runLoadScreen();
        runPower();
        runHome();
        runAmiibo();
        runHoldMenu();
        runManual();
        runFocusFrame();
        runPointedFrames();
        runTapZoom();
        runSelection();
        runFind();
        runInlineEdit();
        runWaiting();
        runSiteIcons();
        if (m_touching)
            m_lastTouchAt = start;
        runStartReload();
        runMii3D();
        if (m_bookOpenAt > 0 && nowMs() >= m_bookOpenAt) {
            m_bookOpenAt = 0;
            openBook();
        }
        if (m_shell->animating())
            redraw();

        // About 30 times a second, 60 while a finger or a glide moves the page, and the rest of the
        // time goes to the main thread and the engine.
        double spent = nowMs() - start;
        int floor = m_gestures.loopFloorMs(m_touching || m_flingX || m_flingY);
        OSSleepTicks(OSMillisecondsToTicks(spent < floor - 1 ? floor - static_cast<int>(spent) : 1));
    }
    Present::Heartbeat::remove();
}

Mode Session::mode() const
{
    if (!m_state.dialog.empty())
        return Mode::Dialog;
    if (!m_state.list.empty())
        return Mode::List;
    if (m_holdMenu && m_holdMenu->model().isOpen())
        return Mode::Menu;
    if (m_viewer && m_viewer->isOpen())
        return Mode::Viewer;
    if (m_state.settings.page != SettingsPage::None)
        return Mode::Settings;
    if (m_state.history.open)
        return Mode::History;
    if (m_state.book.open)
        return Mode::Book;
    return Mode::Page;
}

void Session::readInput()
{
    if (std::exchange(m_openManual, false)) {
        if (m_extras.manual && !manualPage.empty()) {
            logLine("manual: opened from the start page's Manual button");
            load(current(), kManualURL);
        } else
            logLine("manual: Manual tapped, %s", m_extras.manual ? "no manual.html" : "BISCOTTI_WEB_MANUAL=0");
    }
    if (std::exchange(m_openTestPages, false)) {
        logLine("test pages: opened from the About page");
        load(current(), kTestPagesURL);
    }
    if (int slot = std::exchange(m_openFavorite, -1); slot >= 0 && m_bookmarks.at(slot)) {
        m_bookmarks.visit(slot, time(nullptr));
        m_bookmarks.save();
        logLine("start page: opened favorite slot %d, score %u", slot, static_cast<unsigned>(m_bookmarks.at(slot)->score));
        load(current(), m_bookmarks.at(slot)->url);
    }
    if (Page* page = std::exchange(m_tapOnField, nullptr); page == &current() && m_keyboard == Keyboard::None) {
        Biscotti::TextField field;
        if (page->tab->view().focusedTextField(field)) {
            logLine("keyboard: tap with a field focused");
            loginFieldPicked(*page);
            page->tab->view().focusedTextField(field);
            showFieldKeyboard(field);
        }
    }
    VPADStatus status;
    bool padRead = readGamePad(status);
    if (!padRead)
        status = { };
    uint32_t padHold = status.hold;
    // The remotes go on without the GamePad: their pointer always, and their buttons run the frame
    // on an empty GamePad unless a touch the GamePad left down is still held.
    readRemotes(status);
    if (!inputFrame(padRead, status.hold | status.trigger | status.release, m_pad.down())) {
        // With the GamePad gone, or the HOME menu holding it, the player's bar lets go of the
        // touch and the buttons it had.
        m_player->cancel(nowMs() / 1000);
        m_touchOnPlayer = false;
        // X's release won't be seen either, so a roll in the middle of the show stops here.
        if (m_xDownAt >= 0) {
            logLine("curtain: X let go with the GamePad gone, after %.0f ms", nowMs() - m_xDownAt);
            m_xDownAt = -1;
        }
        m_curtainButton.cancel();
        if (m_show.phase() == CurtainShowRun::Phase::Rolling)
            endCurtainShow("cut short, the GamePad went away");
        return;
    }
    // A fade or a give at a limit goes on under a dialog, the keyboard or the player, not only where the page takes input.
    stepLimited();
    stepFade();
    // Actions go by the buttons as they go down, not by the repeats a held button makes.
    uint32_t pressed = (status.hold & ~m_held) | m_remoteEdges.trigger();
    m_held = status.hold;
    if ((pressed & VPAD_BUTTON_HOME) && m_homeNix && m_homeNix->pressed(nowMs())) {
        logLine("home: HOME pressed while it is refused, the sign shows");
        sound(Sound::Error);
    }
    // The keys see every touch: swkbd's suggestions sit where the strip's buttons are, so a tap on
    // one is the keys' or the button's depending on what the text does next.
    if (m_inlineEdit)
        inlineEditTouch(status);
    if (m_screen.keyboardInput(status)) {
        // The finger that closes the keyboard lands on whatever's under it once it's gone.
        m_touching = false;
        m_ignoreTouchUntilUp = true;
        m_keyboardButtons |= status.hold;
        m_holdB.cancel();
        showPress();
        return;
    }
    // B held as the keyboard goes is still backspace: no edge of it reaches the page.
    status.trigger &= ~m_keyboardButtons;
    status.release &= ~m_keyboardButtons;
    m_keyboardButtons &= status.hold;
    status.hold &= ~m_keyboardButtons;
    if (suggestTouch())
        return;
    if (m_extras.repeat) {
        // A held direction comes back as another press, for the page, the lists and the book.
        constexpr uint32_t kRepeating = VPAD_BUTTON_UP | VPAD_BUTTON_DOWN | VPAD_BUTTON_LEFT | VPAD_BUTTON_RIGHT | VPAD_STICK_L_EMULATION_UP
            | VPAD_STICK_L_EMULATION_DOWN | VPAD_STICK_L_EMULATION_LEFT | VPAD_STICK_L_EMULATION_RIGHT;
        double now = nowMs();
        double frames = m_repeatAt > 0 && now - m_repeatAt < 1000 ? (now - m_repeatAt) * kFramesPerMs : 1;
        m_repeatAt = now;
        status.trigger |= m_repeat.step(status.hold & kRepeating, frames);
    }
    if (m_extras.curtain) {
        double now = nowMs();
        double frames = m_curtainAt > 0 && now - m_curtainAt < 1000 ? (now - m_curtainAt) * kFramesPerMs : 1;
        m_curtainAt = now;
        // X is the player's TV button while the player is up. The curtain is the GamePad's X alone.
        bool xHeld = !m_player->isOpen() && (padHold & VPAD_BUTTON_X);
        noteCurtainX(xHeld, now);
        using Action = CurtainButton::Action;
        switch (m_curtainButton.step(xHeld, m_state.curtain, frames, m_extras.curtainShow)) {
        case Action::None:
            break;
        case Action::Close:
            setCurtain(true);
            break;
        case Action::Open:
            setCurtain(false);
            break;
        case Action::ShowStart:
            startCurtainShow();
            break;
        case Action::ShowHit:
            hitCurtainShow();
            break;
        }
        pressed = pressedPastCurtain(pressed, m_remoteEdges.trigger(), VPAD_BUTTON_X);
    }
    if (m_show.active())
        stepCurtainShow();
    if (m_curtainTrace && m_curtainTrace->running())
        traceCurtain(false);
    if (m_sounds) {
        for (const std::string& line : m_sounds->traceDue())
            logLine("sounds trace: %s", line.c_str());
    }
    Touch touch = trackTouch(status);
    noteDialogCursor(pressed, touch);
    touchSounds(touch);
    // A touch on the video controls whose lift the page won't see, since the screen changed under it
    // or something else took the touch, lets go of them now, which ends a drag on the timeline.
    if (m_touchOnVideoControls && touch.phase != Touch::Phase::Ended && (!m_touching || m_touchMode != mode())) {
        m_videoControls->release(-1, -1);
        m_touchOnVideoControls = false;
    }
    m_userInput = (pressed & VPAD_BUTTON_A) ? UserInput::A : UserInput::None;
    // A B held across a dialog or the player closes nothing and goes nowhere.
    if (mode() != Mode::Page || m_player->isOpen())
        m_holdB.cancel();
    switch (mode()) {
    case Mode::Dialog: {
        if (kindInput(pressed, touch))
            break;
        if (formInput(pressed, touch))
            break;
        int answer = dialogInput(pressed, touch);
        if (answer >= 0)
            answerQuestion(answer);
        break;
    }
    case Mode::List:
        // The player's settings lists: the A or B that closes one does nothing to the bar under it.
        if (m_player->isOpen())
            m_player->cancel(nowMs() / 1000);
        listInput(status, pressed, touch);
        break;
    case Mode::Book:
        bookInput(status, pressed, touch);
        break;
    case Mode::Settings:
        settingsInput(status, pressed, touch);
        break;
    case Mode::History:
        historyInput(status, pressed, touch);
        break;
    case Mode::Menu:
        holdMenuInput(status, pressed, touch);
        break;
    case Mode::Viewer:
        viewerInput(status, pressed, touch);
        break;
    case Mode::Page:
        if (m_player->isOpen())
            playerInput(status, pressed, touch);
        else if (m_manual && m_manual->active() && m_manual->tocOpen())
            manualTocInput(pressed, touch);
        else {
            // The manual's toolbar takes the touches on its buttons and the keys it uses.
            bool manualTouch = m_manual && m_manual->active() && manualInput(pressed, touch);
            pageInput(status, pressed, manualTouch ? Touch { } : touch);
            remotesOnPage();
        }
        break;
    }
    m_userInput = UserInput::None;
    showPress();
}

// The remotes' events since the last turn. The pointer hovers the page showing while nothing covers
// it, and the buttons they hold go into status as the GamePad's, so every screen takes them the way
// it takes the GamePad's.
void Session::readRemotes(VPADStatus& status)
{
    m_remoteButtons.clear();
    m_remoteEdges.begin();
    bool onPage = mode() == Mode::Page && !m_player->isOpen() && !m_pages.empty();
    m_remotes.setPointerToPage(onPage);
    auto tv = m_screen.pageRect(true);
    float width = m_screen.pageWidth(), height = m_screen.pageHeight();
    if (width > 0 && height > 0 && tv.width > 0 && tv.height > 0)
        m_remotes.setPicture(tv.x / width, tv.y / height, tv.width / width, tv.height / height);
    if (m_pages.empty())
        return;
    m_remotes.apply(current().tab->view(), m_width, m_height, m_remoteButtons);
    for (const auto& event : m_remoteButtons) {
        using Kind = Present::GamePadEvent::Kind;
        if (event.kind == Kind::Press)
            m_remoteEdges.press(event.button);
        else if (event.kind == Kind::Release)
            m_remoteEdges.release(event.button);
    }
    status.hold |= m_remoteEdges.held();
    status.trigger |= m_remoteEdges.trigger();
    status.release |= m_remoteEdges.release();
    for (const auto& event : m_remotes.events()) {
        if (event.kind == Present::WiimoteEvent::Kind::Tilt)
            logLine("tilt: Wii Remote %d scrolling %s", event.channel, event.pointer ? "on, tip the remote to scroll" : "off");
    }
    if (m_tilt.on() && !onPage)
        tiltStop(m_player->isOpen() ? "the player opened" : "the page isn't showing");
}

// ZL and ZR going down together start and end tilt scrolling, as the stock browser's do, so they
// don't also switch tabs or ask for a term to find. One of them alone goes on as a press once the
// other has had its moment. With BISCOTTI_WEB_TILT_SCROLL=0 they stay as they were.
void Session::tiltChord(uint32_t& pressed)
{
    bool usable = m_extras.tiltScroll && m_stockInput && mode() == Mode::Page && m_keyboard == Keyboard::None && !m_player->isOpen();
    if (!usable) {
        m_shoulders.cancel();
        return;
    }
    auto pair = m_shoulders.step(pressed, VPAD_BUTTON_ZL, VPAD_BUTTON_ZR, nowMs());
    pressed &= ~(VPAD_BUTTON_ZL | VPAD_BUTTON_ZR);
    pressed |= pair.single;
    if (!pair.chord)
        return;
    double scrolled = m_tilt.scrolled();
    if (m_tilt.toggle())
        logLine("tilt: GamePad scrolling on, ZL and ZR together again for off; the pose it is in now is the rest");
    else
        logLine("tilt: GamePad scrolling off, ZL and ZR together; %.0f px scrolled", scrolled);
}

void Session::tiltStop(const char* why)
{
    if (!m_tilt.on())
        return;
    m_tilt.model().stop();
    logLine("tilt: GamePad scrolling off, %s", why);
}

// While it's on, the pad's pitch past the rest and the dead zone scrolls the page.
void Session::tiltStep(const VPADStatus& status)
{
    if (!m_tilt.on())
        return;
    double now = nowMs();
    double pixels = m_tilt.read(status.accelorometer.acc.y, status.accelorometer.acc.z, now);
    if (m_loupe)
        m_loupe->setTilt(m_tilt.model().delta());
    if (pixels == 0)
        return;
    if (now - m_tiltLogAt >= 1000) {
        m_tiltLogAt = now;
        logLine("tilt: GamePad %.1f degrees from the rest, %.0f px a second %s", m_tilt.model().delta(), std::fabs(m_tilt.model().speed()), m_tilt.model().speed() < 0 ? "up" : "down");
    }
    scrollPage(0, pixels);
}

// The pointer's moves light what it's over, with the bar's touch sound and the remote's hover pulse,
// and a click does what a tap there on the GamePad's bar does. A, B, + and the D-pad come as the
// GamePad's buttons through readRemotes, so they play, close, open the settings and scrub as
// the GamePad's do. A press of A with the hand off the TV is the GamePad's A.
void Session::remotesInPlayer()
{
    double now = nowMs() / 1000;
    bool changed = false;
    for (const auto& event : m_remotes.events()) {
        using Kind = Present::WiimoteEvent::Kind;
        if (event.kind == Kind::PointerMove) {
            bool was = m_player->pointerShown();
            uint32_t before = m_playerHover;
            m_playerHover = m_player->pointerMove(event.x, event.y, now);
            if (!was)
                logLine("media: a Wii Remote points at the TV, the player's bar shows there");
            if (m_playerHover != before) {
                m_remotes.hover(m_playerHover);
                if (m_playerHover) {
                    logLine("media: the Wii Remote is over %s in the player", m_player->targetName(m_playerHover));
                    if (m_extras.playerSounds)
                        sound(Sound::PlayerTouchOn);
                }
            }
            changed |= !was || m_playerHover != before;
        } else if (event.kind == Kind::PointerHide) {
            if (m_player->pointerShown())
                logLine("media: the Wii Remote left the TV, the player's bar goes from it");
            m_player->pointerHide();
            if (m_playerHover)
                m_remotes.hover(0);
            m_playerHover = 0;
            changed = true;
        } else if (event.kind == Kind::PointerUp) {
            double padX, padY;
            PlayerTransport::fromTv(event.x, event.y, padX, padY);
            logLine("media: a Wii Remote click on %s in the player", m_player->partName(static_cast<int>(padX), static_cast<int>(padY)));
            m_player->pointerClick(event.x, event.y, now);
            changed = true;
        }
    }
    if (changed) {
        ++m_state.pageOverlay;
        redraw();
    }
}

// A remote's click lands where A went down, and its drag scrolls the page, as a finger's do.
void Session::remotesOnPage()
{
    for (const auto& event : m_remotes.appEvents()) {
        if (event.kind == Present::WiimoteEvent::Kind::PointerUp) {
            int x, y;
            if (m_remotes.toView(event.x, event.y, x, y))
                clickPageAt(x, y);
        } else if (event.kind == Present::WiimoteEvent::Kind::Scroll) {
            // The logic's pixels are a 1280x720 page's.
            scrollPage(event.dx * m_width / 1280.0, event.dy * m_height / 720.0);
        }
    }
}

bool Session::readGamePad(VPADStatus& status)
{
    if (!m_input.status(status)) {
        // A GamePad gone with a finger down takes the touch with it, with no tap, so the remotes'
        // buttons run the frames. The screen it began on lets go of it, a page drag gets its up. The
        // lift it queued comes once it's back, and finds nothing down.
        if (m_pad.down()) {
            m_pad.cancel();
            if (m_touching && m_touchOwner.drop())
                abortTouch(m_touchOwner.mode());
            m_touching = false;
            m_ignoreTouchUntilUp = true;
            logLine("touch: the GamePad went away with a finger down, the touch is dropped");
        }
        return false;
    }
    m_padEvents.clear();
    m_input.take(m_padEvents);
    m_pad.begin();
    for (auto& event : m_padEvents) {
        using Kind = Present::GamePadEvent::Kind;
        using Fold = PadTouchFold::Kind;
        if (event.kind == Kind::TouchDown)
            m_pad.event(Fold::Down, event.x, event.y);
        else if (event.kind == Kind::TouchMove)
            m_pad.event(Fold::Move, event.x, event.y);
        else if (event.kind == Kind::TouchUp)
            m_pad.event(Fold::Up, event.x, event.y, event.speedX, event.speedY);
    }
    return true;
}

bool Session::padTouch(int& x, int& y) const
{
    if (!m_pad.down())
        return false;
    x = m_pad.x();
    y = m_pad.y();
    return true;
}

Touch Session::trackTouch(VPADStatus&)
{
    Touch touch;
    int x = 0;
    int y = 0;
    bool down = padTouch(x, y);
    if (m_ignoreTouchUntilUp) {
        if (!down) {
            m_ignoreTouchUntilUp = false;
            logLine("touch: the one that closed the keyboard lifted, touches count again");
        }
        m_touching = false;
        return touch;
    }
    if (down && !m_touching) {
        m_touching = true;
        m_touchMode = mode();
        m_touchOwner.begin(m_touchMode);
        m_touchStartX = m_touchX = x;
        m_touchStartY = m_touchY = y;
        m_dragging = false;
        m_touchDownAt = m_touchMovedAt = nowMs();
        m_touchDownHit = m_shell->hit(x, y);
        m_touchFarthest = 0;
        m_touchSpeed = 0;
        touch.phase = Touch::Phase::Began;
    } else if (down) {
        touch.dx = x - m_touchX;
        touch.dy = y - m_touchY;
        m_touchX = x;
        m_touchY = y;
        m_touchFarthest = std::max({ m_touchFarthest, std::abs(x - m_touchStartX), std::abs(y - m_touchStartY) });
        if (!m_dragging && m_touchFarthest > m_tapSlop)
            m_dragging = true;
        double now = nowMs();
        m_touchSpeed = std::hypot(touch.dx, touch.dy) / std::max(1.0, (now - m_touchMovedAt) * kFramesPerMs);
        m_touchMovedAt = now;
        touch.phase = Touch::Phase::Moved;
    } else if (m_touching) {
        m_touching = false;
        m_liftSpeedX = m_pad.speedX();
        m_liftSpeedY = m_pad.speedY();
        touch.phase = Touch::Phase::Ended;
        logTouch();
    }
    // A touch belongs to what was up when it began, so one that began on the page does nothing to a
    // dialog that came up since. The screen it began on lets go of it as that one comes up.
    if (touch.phase != Touch::Phase::None && !m_touchOwner.owns(mode())) {
        if (m_touchOwner.lose(mode())) {
            logLine("touch: the screen changed under the finger, the one it began on lets go of the touch");
            abortTouch(m_touchOwner.mode());
        }
        touch.phase = Touch::Phase::None;
    }
    touch.x = m_touchX;
    touch.y = m_touchY;
    touch.startX = m_touchStartX;
    touch.startY = m_touchStartY;
    touch.dragged = m_dragging;
    return touch;
}

// What the screen a touch began on keeps of it between its Began and its Ended, put down when the
// screen changes under the finger or the GamePad goes, and its Ended will never come: the TV's touch
// mark, the long press, a bookmark the finger picked up and a row it was timing.
void Session::abortTouch(Mode old)
{
    switch (old) {
    case Mode::Page:
        if (m_touchMark)
            m_touchMark->lift(nowMs());
        m_longPress.up();
        endPageDrag(m_touchX, m_touchY);
        m_flingX = m_flingY = 0;
        break;
    case Mode::Book:
        if (m_state.book.lifted >= 0) {
            logLine("bookmarks: slot %d put back, the screen changed under the finger", m_state.book.lifted);
            m_state.book.lifted = -1;
            redraw();
        }
        m_bookHoldStart = 0;
        break;
    case Mode::History:
        m_historyHoldStart = 0;
        break;
    default:
        break;
    }
}

// One line for each touch as it lifts: where it went down and came up, how far it got, how long it
// took, and what it was. A drag of the page let go of at kFlingStop pixels a frame or more flings.
void Session::logTouch() const
{
    const char* what = !m_dragging ? "click" : m_pageDrag ? "drag to the page" : "drag";
    double speed = m_liftFling ? std::hypot(m_liftSpeedX, m_liftSpeedY) : m_touchSpeed;
    if (m_dragging && !m_pageDrag && m_touchMode == Mode::Page && m_touchDownHit.target == Target::Page && !m_touchOnVideoControls && !m_touchOnPlayer
        && speed >= kFlingStop)
        what = "fling";
    char on[96];
    if (!m_touchOwner.owns(mode()))
        snprintf(on, sizeof(on), "nothing, the screen changed under it");
    else if (m_touchOnVideoControls)
        snprintf(on, sizeof(on), "video controls %s", m_videoControls->touchedPart());
    else if (m_touchOnPlayer)
        snprintf(on, sizeof(on), "full-screen player %s", m_playerPart);
    else if (m_touchDownHit.target == Target::Book)
        snprintf(on, sizeof(on), "book %s slot %d", bookItemName(m_touchDownHit.book), m_touchDownHit.index);
    else if (m_touchDownHit.index >= 0)
        snprintf(on, sizeof(on), "%s %d", targetName(m_touchDownHit.target), m_touchDownHit.index);
    else
        snprintf(on, sizeof(on), "%s", targetName(m_touchDownHit.target));
    logLine("touch: down %d,%d up %d,%d farthest %d px in %.0f ms, lift %.1f px/frame (fit %.1f,%.1f, last step %.1f) -> %s on %s", m_touchStartX,
        m_touchStartY, m_touchX, m_touchY, m_touchFarthest, nowMs() - m_touchDownAt, speed, m_liftSpeedX, m_liftSpeedY, m_touchSpeed, what, on);
}

void Session::pageInput(VPADStatus& status, uint32_t pressed, const Touch& touch)
{
    auto& view = current().tab->view();

    // A touch on the page goes to the video controls first, and one they take stays theirs.
    bool controls = m_touchOnVideoControls
        || (touch.phase == Touch::Phase::Began && m_shell->hit(touch.x, touch.y).target == Target::Page);
    if (controls)
        controls = videoControlsTouch(touch);
    bool tip = !controls && tipTouch(touch);
    bool selecting = !controls && !tip && (selectionTouch(touch) || findTouch(touch));
    switch (controls || selecting || tip ? Touch::Phase::None : touch.phase) {
    case Touch::Phase::Began:
        m_touchTarget = m_shell->hit(touch.x, touch.y);
        if (!m_extras.uiSoundsExtra && m_touchTarget.target != Target::None && m_touchTarget.target != Target::Page && m_touchTarget.target != Target::Outside)
            sound(Sound::TouchOn);
        m_flingX = m_flingY = 0;
        m_dragX = m_dragY = 0;
        m_tally = { };
        m_dragLogged = false;
        m_dragAt = nowMs();
        // A touch near the page's right or bottom edge brings the scroll indicators up.
        if (m_indicators && m_touchTarget.target == Target::Page) {
            auto rect = m_screen.pageRect(false);
            if (nearIndicatorEdge({ rect.x, rect.y, rect.width, rect.height }, touch.x, touch.y, m_indicators->gamePadThickness()))
                m_indicators->wake(m_dragAt);
        }
        if (m_holdMenu && m_touchTarget.target == Target::Page)
            m_longPress.down(touch.x, touch.y, m_dragAt);
        m_pointedKind = PointedKind::None;
        if (m_touchTarget.target == Target::Page)
            beginPointed(touch.x, touch.y);
        // Where the page takes the finger as the mouse, like a map with touch-action: none.
        m_pageDrag = false;
        m_rawStart = false;
        if (m_extras.dragPage && m_touchTarget.target == Target::Page) {
            int pageX, pageY;
            m_rawStart = pagePoint(touch.x, touch.y, pageX, pageY) && view.wantsRawPointer(pageX, pageY);
        }
        // Touching the page puts the strip of tabs away.
        if (m_touchTarget.target == Target::Page && m_state.tabStrip) {
            m_state.tabStrip = false;
            m_stripCloseAt = 0;
            redraw();
        }
        break;
    case Touch::Phase::Moved:
        // Held still on the page, the long-press menu for what's under the finger.
        m_longPress.move(touch.x, touch.y);
        if (m_holdMenu && m_touchTarget.target == Target::Page && m_longPress.fire(nowMs())) {
            openHoldMenu(touch.startX, touch.startY);
            break;
        }
        // Dragging the page scrolls it, the content following the finger, or with drag.invert going
        // against it.
        if (m_touchTarget.target == Target::Page && touch.dragged) {
            m_doubleTap.reset();
            // The page takes the drag as the mouse where it began on a part that wants the finger.
            if (!m_dragLogged && !m_pageDrag) {
                DragStart start;
                start.pan = m_rawStart ? TouchPan::None : TouchPan::Auto;
                if (dragUse(m_extras.dragPage, start, touch.x - touch.startX, touch.y - touch.startY) == DragUse::Page)
                    beginPageDrag(touch.startX, touch.startY);
            }
            if (m_pageDrag) {
                int pageX, pageY;
                pagePoint(touch.x, touch.y, pageX, pageY);
                view.pointer(Biscotti::Pointer::Move, pageX, pageY);
                ++m_pageDragMoves;
                break;
            }
            // A drag that starts along an axis stays on it until the finger goes well off it.
            if (!m_dragLogged)
                m_axisLock.start(touch.x - touch.startX, touch.y - touch.startY, m_gestures.axisLock, m_gestures.axisLockRatio, m_tapSlop);
            double dx = touch.dx;
            double dy = touch.dy;
            m_axisLock.filter(dx, dy);
            auto move = dragScroll(dx, dy, m_dragInvert);
            if (!m_dragLogged)
                logDragStart(touch.dx, touch.dy, move);
            scrollAtTouch(touch.x, touch.y, m_dragLogged ? Biscotti::ScrollPhase::Changed : Biscotti::ScrollPhase::Began);
            m_dragLogged = true;
            scrollGamePad(move.x, move.y);
            m_scrollAt.phase = Biscotti::ScrollPhase::None;
            double now = nowMs();
            if (m_touchMark) {
                auto pad = m_screen.pageRect(false);
                auto tv = m_screen.pageRect(true);
                m_touchMark->hold(touch.x, touch.y, { pad.x, pad.y, pad.width, pad.height }, { tv.x, tv.y, tv.width, tv.height }, now);
            }
            double frames = std::max(1.0, (now - m_dragAt) * kFramesPerMs);
            m_dragX = move.x / frames;
            m_dragY = move.y / frames;
            m_dragAt = now;
        }
        break;
    case Touch::Phase::Ended:
        if (m_touchMark)
            m_touchMark->lift(nowMs());
        m_longPress.up();
        if (m_touchTarget.target == Target::Page) {
            if (m_pageDrag)
                endPageDrag(touch.x, touch.y);
            else if (m_longPress.fired())
                logLine("hold menu: the long press lifted, no tap");
            else if (!touch.dragged) {
                if (m_ripples) {
                    auto pad = m_screen.pageRect(false);
                    auto tv = m_screen.pageRect(true);
                    m_ripples->tap(touch.startX, touch.startY, { pad.x, pad.y, pad.width, pad.height }, { tv.x, tv.y, tv.width, tv.height }, nowMs());
                }
                if (!doubleTapZoom(touch.startX, touch.startY))
                    clickPage(touch.startX, touch.startY);
            } else {
                auto fling = releaseFling({ m_dragX, m_dragY }, m_liftSpeedX, m_liftSpeedY, m_liftFling, m_dragInvert);
                m_flingX = fling.x;
                m_flingY = fling.y;
                // A locked drag glides along its axis only.
                if (m_axisLock.axis() == Present::AxisLock::Axis::X)
                    m_flingY = 0;
                else if (m_axisLock.axis() == Present::AxisLock::Axis::Y)
                    m_flingX = 0;
                scrollAtTouch(touch.x, touch.y, Biscotti::ScrollPhase::None);
                m_flingPage = current().id;
                logDrag();
            }
        } else {
            auto release = m_shell->hit(touch.x, touch.y);
            if (release.target == m_touchTarget.target && release.index == m_touchTarget.index) {
                // The button plays Decide as it's used, Unselect when the finger slid off.
                m_state.decided = release.target;
                m_state.decidedAt = nowMs();
                if (m_stateLogs < 12 && m_touchTarget.target != Target::Page) {
                    ++m_stateLogs;
                    logLine("state motion: %s used, Decide", targetName(release.target));
                }
                if (m_controlRipples && release.target != Target::None && release.target != Target::Outside) {
                    // The GamePad's own buttons aren't on the TV, so the TV box is empty.
                    m_controlRipples->tap(touch.startX, touch.startY, { 0, 0, kGamePadWidth, kGamePadHeight }, { 0, 0, 0, 0 }, nowMs());
                    if (m_rippleLines < 20) {
                        ++m_rippleLines;
                        logLine("touch: small ripple for %s", targetName(release.target));
                    }
                }
                activate(release);
            } else if (m_touchTarget.target != Target::None && m_touchTarget.target != Target::Page && m_touchTarget.target != Target::Outside && m_stateLogs < 12) {
                ++m_stateLogs;
                logLine("state motion: %s let go off the button, Unselect", targetName(m_touchTarget.target));
            }
        }
        break;
    case Touch::Phase::None:
        break;
    }

    if ((pressed & VPAD_BUTTON_B) && m_selection.state() == TextSelection::State::Shown) {
        endSelection("B");
        pressed &= ~VPAD_BUTTON_B;
    }
    if (m_find.active() && (pressed & VPAD_BUTTON_B)) {
        endFind("B");
        pressed &= ~VPAD_BUTTON_B;
    }
    tiltChord(pressed);
    // Each of a chord's buttons waits for the other a moment before it counts alone.
    if (m_findBar && m_stockInput && !m_extras.tiltScroll && mode() == Mode::Page && m_keyboard == Keyboard::None) {
        auto pair = m_findPair.step(pressed, VPAD_BUTTON_ZL, VPAD_BUTTON_ZR, nowMs());
        pressed &= ~(VPAD_BUTTON_ZL | VPAD_BUTTON_ZR);
        pressed |= pair.single;
        if (pair.chord) {
            endSelection("find");
            logLine("find: ZL and ZR, asking for a term");
            showKeyboard(Keyboard::Find, m_find.term(), ownText("Own_Keyboard_FindGuide"));
            m_keyboardPage = &current();
        }
    } else
        m_findPair.cancel();
    if (pressed & VPAD_BUTTON_A) {
        m_lastInput = nowMs();
        // A on a text field that has focus brings the keyboard back.
        Biscotti::TextField field;
        if (view.focusedTextField(field)) {
            loginFieldPicked(current());
            view.focusedTextField(field);
            showFieldKeyboard(field);
            // The page never saw this A go down, so it doesn't see it come up.
            m_keyboardButtons |= VPAD_BUTTON_A;
            return;
        }
    }
    // B takes the page's element out of fullscreen in place of what it does otherwise.
    Biscotti::FullscreenElement fullscreen;
    if ((status.trigger & VPAD_BUTTON_B) && current().tab->fullscreenElement(fullscreen)) {
        logPage(current(), "B takes the page's element out of fullscreen");
        current().tab->exitFullscreen();
        status.trigger &= ~VPAD_BUTTON_B;
        pressed &= ~VPAD_BUTTON_B;
    }
    struct Mapping {
        uint32_t button;
        Biscotti::Key key;
    };
    // With spatial navigation on, the D-pad moves between links and fields.
    static const Mapping keys[] = {
        { VPAD_BUTTON_UP, Biscotti::Key::Up },
        { VPAD_BUTTON_DOWN, Biscotti::Key::Down },
        { VPAD_BUTTON_LEFT, Biscotti::Key::Left },
        { VPAD_BUTTON_RIGHT, Biscotti::Key::Right },
        { VPAD_BUTTON_A, Biscotti::Key::Enter },
    };
    static const Mapping oldKeys[] = {
        { VPAD_BUTTON_B, Biscotti::Key::Escape },
        { VPAD_BUTTON_ZL, Biscotti::Key::PageUp },
        { VPAD_BUTTON_ZR, Biscotti::Key::PageDown },
    };
    auto press = [&](const Mapping& mapping) {
        if (status.trigger & mapping.button)
            view.key(mapping.key, true);
        if (status.release & mapping.button)
            view.key(mapping.key, false);
    };
    for (auto& mapping : keys)
        press(mapping);
    if (status.trigger & (VPAD_BUTTON_UP | VPAD_BUTTON_DOWN | VPAD_BUTTON_LEFT | VPAD_BUTTON_RIGHT))
        m_focusPressed = true;
    if (!m_stockInput) {
        for (auto& mapping : oldKeys)
            press(mapping);
        pressed &= ~(VPAD_BUTTON_B | VPAD_BUTTON_ZL | VPAD_BUTTON_ZR);
    }
    uint32_t backButtons = VPAD_BUTTON_L;
    if (m_stockInput && m_extras.holdB) {
        // B goes back as it lifts, unless it was held long enough to close the tab.
        if (pressed & VPAD_BUTTON_B)
            m_holdB.press(nowMs());
        if (m_holdB.down() && !(status.hold & VPAD_BUTTON_B) && m_holdB.release() == ButtonHold::Lift::Tap)
            pressKey(Target::Back);
        if (m_holdB.fire(nowMs())) {
            logPage(current(), "B held %.0f ms, %d open", m_holdB.holdMs(), static_cast<int>(m_pages.size()));
            closeTab(m_current);
            return;
        }
    } else
        backButtons |= VPAD_BUTTON_B;
    if (pressed & backButtons)
        pressKey(Target::Back);
    if (pressed & VPAD_BUTTON_R)
        pressKey(Target::Forward);
    if (m_extras.screenshot && mode() == Mode::Page) {
        auto pair = m_shotPair.step(pressed, VPAD_BUTTON_MINUS, VPAD_BUTTON_PLUS, nowMs());
        pressed &= ~(VPAD_BUTTON_MINUS | VPAD_BUTTON_PLUS);
        pressed |= pair.single;
        if (pair.chord)
            takeScreenshots();
    } else
        m_shotPair.cancel();
    if (pressed & VPAD_BUTTON_MINUS)
        pressKey(Target::ZoomOut);
    if (pressed & VPAD_BUTTON_PLUS)
        pressKey(Target::ZoomIn);
    if (pressed & VPAD_BUTTON_X)
        activate({ Target::Address, -1 });
    if (pressed & VPAD_BUTTON_Y)
        pressKey(Target::Bookmarks);
    if ((pressed & VPAD_BUTTON_STICK_L) && m_extras.stickToolbar) {
        m_state.toolbarHidden = !m_state.toolbarHidden;
        m_state.tabStrip = false;
        logLine("toolbar: %s, left stick", m_state.toolbarHidden ? "hidden" : "shown");
        placePage();
        redraw();
    }
    if ((pressed & VPAD_BUTTON_STICK_R) && m_extras.stickZoom)
        zoomByStick(current());
    // ZL and ZR go to the tab to the left and right, stopping at the ends.
    if (pressed & (VPAD_BUTTON_ZL | VPAD_BUTTON_ZR)) {
        int next = m_current + (pressed & VPAD_BUTTON_ZL ? -1 : 1);
        if (next >= 0 && next < static_cast<int>(m_pages.size()) && m_switchTo < 0)
            m_switchTo = next;
    }
    tiltStep(status);
    stepFrames(status, touch);
}

// The page grows a little at the closest zoom and shrinks at the furthest, over the Desk layout's
// ZoomInLimited and ZoomOutLimited, and gives with PrevLimited when B has nothing to go back to. The scale is how much the layout's canvas grows, and the page's
// box takes it about its middle.
void Session::stepLimited()
{
    if (!m_limited)
        return;
    namespace D = browser_ui::Desk;
    static Scene desk(D::kLayout);
    int animation = m_limitedAnim;
    float frame = static_cast<float>((nowMs() - m_limitedAt) * kFramesPerMs);
    bool over = frame >= D::kLayout.animations[animation].frames;
    float scale = 1;
    if (!over) {
        desk.reset();
        // Drawn 100 times over, so the pixel rounding of the rectangle doesn't show in the ratio.
        constexpr PanePoint kBig { 0, 0, 100, 100 };
        auto rest = desk.paneRect(D::L_Canvas, kBig);
        desk.animate(animation, frame);
        auto now = desk.paneRect(D::L_Canvas, kBig);
        scale = rest.width > 0 ? static_cast<float>(now.width) / rest.width : 1;
    }
    m_limited = !over;
    if (scale != m_limitedScale || over) {
        m_limitedScale = scale;
        placePage(false);
        redraw();
    }
}

// Starts a fade over any that's on. The page at 0 alpha takes its composited layers off too.
void Session::startFade(const char* what, int first, int then)
{
    if (!m_extras.pageFade)
        return;
    const auto& animations = browser_ui::Desk::kLayout.animations;
    m_fadeAnims[0] = first;
    m_fadeAnims[1] = then;
    m_fadeStep = 0;
    m_fadeAt = nowMs();
    if (then >= 0)
        logLine("page fade: %s, %s then %s", what, animations[first].name, animations[then].name);
    else
        logLine("page fade: %s, %s", what, animations[first].name);
    stepFade();
}

void Session::stepFade()
{
    if (m_fadeStep > 1 || m_fadeAnims[m_fadeStep] < 0)
        return;
    static Scene desk(browser_ui::Desk::kLayout);
    int animation = m_fadeAnims[m_fadeStep];
    float frame = static_cast<float>((nowMs() - m_fadeAt) * kFramesPerMs);
    DeskPose pose = deskPose(desk, animation, frame);
    if (frame >= browser_ui::Desk::kLayout.animations[animation].frames) {
        m_fadeAt = nowMs();
        if (++m_fadeStep > 1 || m_fadeAnims[m_fadeStep] < 0) {
            // Over: the page goes back to how it always draws.
            pose = DeskPose();
            m_fadeStep = 2;
        }
    }
    if (pose.alpha != m_fadeAlpha) {
        m_fadeAlpha = pose.alpha;
        m_screen.setPageAlpha(true, pose.alpha);
        m_screen.setPageAlpha(false, pose.alpha);
    }
    if (pose.scale != m_fadeScale) {
        m_fadeScale = pose.scale;
        placePage(false);
        redraw();
    }
}

void Session::stepFrames(VPADStatus& status, const Touch& touch)
{
    // A slow loop, a heavy page's 150-400 ms say, steps every frame it took. After a gap of a
    // second or more, like a dialog that was up, the page picks up from a frame.
    double now = nowMs();
    m_frames = m_framesAt > 0 && now - m_framesAt < 1000 ? m_frames + (now - m_framesAt) * kFramesPerMs : 1;
    m_framesAt = now;
    Page& page = current();
    double zoom = zoomOf(page);
    double stickX;
    double stickY;
    stickPosition(status.leftStick, stickX, stickY);
    double zoomX;
    double zoomY;
    stickPosition(status.rightStick, zoomX, zoomY);
    if (!m_sticksOn)
        stickX = stickY = zoomX = zoomY = 0;
    if (!m_stockInput) {
        stickX = std::clamp(stickX + zoomX, -1.0, 1.0);
        stickY = std::clamp(stickY + zoomY, -1.0, 1.0);
        zoomX = zoomY = 0;
    }
    if (zoomLocked(page)) {
        if (zoomY)
            zoomIgnored(page, "right stick tilt");
        zoomY = 0;
        page.zoomSpeed = 0;
        if (page.zoom > 0)
            resetZoom(page);
        zoom = zoomOf(page);
    }
    if (zoomY)
        page.zoomStart = 0;
    double scrollX = 0;
    double scrollY = 0;
    for (; m_frames >= 1; m_frames -= 1) {
        // The left stick takes the view the way it's pushed, up the page when it's pushed up.
        double length = std::sqrt(stickX * stickX + stickY * stickY);
        auto stick = stickScroll(stickX, stickY);
        if (length && !m_stickPushed)
            logStickStart(stickX, stickY, stick);
        m_stickPushed = length > 0;
        double targetX = stick.x;
        double targetY = stick.y;
        if (length * length >= kStickFull * kStickFull) {
            if (!m_stickSteady || (stickX * m_stickStartX + stickY * m_stickStartY) / length < std::sqrt(0.5)) {
                m_stickSteady = 0;
                m_stickStartX = stickX / length;
                m_stickStartY = stickY / length;
            }
            ++m_stickSteady;
        } else
            m_stickSteady = 0;
        double speed = heldStickSpeed(m_stickSteady);
        targetX *= speed;
        targetY *= speed;
        if (!length)
            m_stickBlend = 1;
        else
            m_stickBlend = std::max(kStickBlendFloor, m_stickBlend - 1 / (kStickBlendFrames * zoom));
        double ease = std::min(1.0, (1 - m_stickBlend) * length + m_stickBlend);
        m_stickX += (targetX - m_stickX) * ease;
        m_stickY += (targetY - m_stickY) * ease;
        if (std::fabs(targetX - m_stickX) < kStickSnap)
            m_stickX = targetX;
        if (std::fabs(targetY - m_stickY) < kStickSnap)
            m_stickY = targetY;
        scrollX += m_stickX;
        scrollY += m_stickY;

        // A page let go of mid-drag glides on, slowing.
        if (touch.phase == Touch::Phase::None && !m_touching) {
            stopFlingAtEnds();
            scrollX += m_flingX;
            scrollY += m_flingY;
            if (m_flingX || m_flingY)
                m_scrollAt.phase = Biscotti::ScrollPhase::Momentum;
            m_flingX *= kFlingSlowing;
            m_flingY *= kFlingSlowing;
            if (std::hypot(m_flingX, m_flingY) < kFlingStop)
                m_flingX = m_flingY = 0;
        }

        // The right stick zooms in pushed up and out pulled down.
        double target = kStickZoomRate * zoomY;
        if (!zoomY && !page.zoomSpeed)
            page.zoomBlend = 1;
        else
            page.zoomBlend = std::max(kZoomBlendFloor, page.zoomBlend - 1 / kZoomBlendFrames);
        double zoomEase = std::min(1.0, (1 - page.zoomBlend) * zoomY * zoomY + page.zoomBlend);
        page.zoomSpeed += (target - page.zoomSpeed) * zoomEase;
        if (std::fabs(target - page.zoomSpeed) < kZoomSnap)
            page.zoomSpeed = target;
        zoom = std::clamp(zoom * std::exp2(page.zoomSpeed), m_stockInput ? kZoomMin : zoomLevels().front(), kZoomMax);
    }
    if (scrollX || scrollY)
        scrollGamePad(scrollX, scrollY);
    m_scrollAt.phase = Biscotti::ScrollPhase::None;
    // A button's zoom goes on from where it started, evenly in powers of 2.
    if (page.zoomStart > 0) {
        double done = std::min(1.0, (now - page.zoomStart) * kFramesPerMs / kZoomFrames);
        zoom = page.zoomFrom * std::pow(page.zoomTo / page.zoomFrom, done);
        if (done >= 1)
            page.zoomStart = 0;
    }
    if (std::fabs(zoom - zoomOf(page)) > 1e-6)
        setZoom(page, zoom);
}

// A bar button shows pressed while the touch that began on it stays on it.
void Session::showPress()
{
    Target pressed = Target::None;
    if (m_touching && m_touchMode == Mode::Page && mode() == Mode::Page && m_touchTarget.target != Target::Page
        && m_shell->hit(m_touchX, m_touchY).target == m_touchTarget.target)
        pressed = m_touchTarget.target;
    if (pressed != m_state.pressed) {
        m_state.pressed = pressed;
        redraw();
    }
}

void Session::sound(Sound which, double rate, bool gamePadOnly)
{
    if (!m_sounds)
        return;
    m_sounds->play(which, rate, gamePadOnly);
    if (!m_sounds->traceLine().empty())
        logLine("sounds trace: %s", m_sounds->traceLine().c_str());
    if (m_soundsLogged < 40) {
        ++m_soundsLogged;
        logLine("sounds: %s, voice %u%s", soundName(which), m_sounds->lastVoice(), m_sounds->lastCut() ? ", cut off one still playing" : "");
    }
}

// One of the sounds the extras add. Each event reaches the log once a second at most, so a long
// scroll shows a line and not a hundred.
void Session::uiSound(Sound which)
{
    if (!m_sounds)
        return;
    m_sounds->play(which);
    if (!m_sounds->traceLine().empty())
        logLine("sounds trace: %s", m_sounds->traceLine().c_str());
    if (m_soundGate.allow(static_cast<size_t>(which), nowMs()))
        logLine("sounds: %s, extra", soundName(which));
}

// What a finger makes on each thing it can land on. The toolbar's buttons are the stock browser's
// SE_SF_ family and the other screens' are its SE_CMN_ one; a Settings row and a bookmark give the
// tap and no Cancel, since a drag from them scrolls or moves them.
PressSpec Session::pressSpec(const Hit& hit) const
{
    const PressSpec toolbar { Sound::PlayerTouchOn, Sound::ToolbarTouchCancel, true };
    const PressSpec button { Sound::TouchOn, Sound::TouchCancel, true };
    const PressSpec row { Sound::TouchOn, Sound::Count, false };
    switch (mode()) {
    case Mode::Page:
        if (m_player->isOpen())
            return { };
        switch (hit.target) {
        case Target::Close:
        case Target::Bookmarks:
        case Target::Tabs:
        case Target::Search:
        case Target::Back:
        case Target::Forward:
        case Target::StripTab:
        case Target::StripClose:
        case Target::StripAdd:
            return toolbar;
        case Target::Settings:
        case Target::StartPage:
        case Target::PageInfo:
        case Target::Address:
        case Target::StopReload:
        case Target::ZoomOut:
        case Target::ZoomIn:
            return button;
        default:
            return { };
        }
    case Mode::Dialog:
        return hit.target == Target::DialogButton ? button : PressSpec { };
    case Mode::Settings:
        if (hit.target != Target::Setting)
            return { };
        switch (hit.setting) {
        case SettingsItem::None:
        case SettingsItem::ScrollArea:
            return { };
        case SettingsItem::ScrollBar:
            return { Sound::BarKnob, Sound::Count, false };
        case SettingsItem::Back:
        case SettingsItem::Confirm:
            return button;
        default:
            return row;
        }
    case Mode::Book:
        switch (hit.book) {
        case BookItem::Bookmark:
            return row;
        case BookItem::Edit:
        case BookItem::StartPage:
        case BookItem::Back:
        case BookItem::Add:
        case BookItem::EditDelete:
        case BookItem::EditDone:
            return button;
        default:
            return { };
        }
    default:
        return { };
    }
}

// The tap as a finger lands on a button and the Cancel as it slides off before it lifts. What the
// lift plays is each screen's own.
void Session::touchSounds(const Touch& touch)
{
    if (!m_extras.uiSoundsExtra || !m_sounds)
        return;
    if (touch.phase == Touch::Phase::Began) {
        m_pressHit = m_shell->hit(touch.x, touch.y);
        m_pressSpec = m_shell->dialogOpening(nowMs()) ? PressSpec { } : pressSpec(m_pressHit);
        if (m_press.down(m_pressSpec.down != Sound::Count, m_pressSpec.cancels) == PressEvent::Down)
            uiSound(m_pressSpec.down);
        return;
    }
    if (touch.phase != Touch::Phase::Moved && touch.phase != Touch::Phase::Ended)
        return;
    // Settings counts a drag as off the button, as its pressed look does.
    auto at = m_shell->hit(touch.x, touch.y);
    bool on = at.target == m_pressHit.target && at.index == m_pressHit.index && at.book == m_pressHit.book && at.setting == m_pressHit.setting
        && !(mode() == Mode::Settings && touch.dragged);
    PressEvent event = touch.phase == Touch::Phase::Ended ? m_press.up(on) : m_press.move(on);
    if (event == PressEvent::Cancel)
        uiSound(m_pressSpec.cancel);
}

// A scroll bar's click for each stretch scrolled and its stop at either end, from where it was to where it is.
void Session::scrollSound(float before, float position, float limit, Sound end)
{
    if (!m_extras.uiSoundsExtra || !m_sounds)
        return;
    switch (m_scrollSounds.move(before, position, limit)) {
    case ScrollSounds::Event::Click:
        uiSound(Sound::ScrollClick);
        break;
    case ScrollSounds::Event::End:
        uiSound(end);
        break;
    case ScrollSounds::Event::None:
        break;
    }
}

// The video player's touches and buttons, each in the bar's sound. They go on the UI sounds' own
// voices, so the video's audio never stops for one.
void Session::playCues(const std::vector<Present::MediaControls::Cue>& cues)
{
    if (!m_extras.playerSounds)
        return;
    for (auto cue : cues) {
        CuePlay play = playFor(cue);
        sound(play.sound, play.rate, play.gamePadOnly);
    }
}

// A dialog's last button says yes, as in the console browser's, and the rest or B back out.
static Sound answerSound(int answer, int buttons)
{
    return answer >= 0 && answer == buttons - 1 ? Sound::Decide : Sound::Cancel;
}

// The sound each chrome button makes as the finger comes off it.
static Sound activateSound(Target target, int index, int current, bool extras)
{
    switch (target) {
    case Target::Close:
        return Sound::Quit;
    case Target::Bookmarks:
        return Sound::Bookmarks;
    case Target::Tabs:
        return Sound::Tabs;
    case Target::StripTab:
        return index < current ? Sound::PreviousTab : Sound::NextTab;
    case Target::StripClose:
        return Sound::CloseTab;
    case Target::StripAdd:
        return Sound::AddTab;
    case Target::Back:
    case Target::Forward:
        return Sound::Button;
    case Target::Search:
        // The archive mutes it, so the tap is all the button makes.
        return extras ? Sound::SearchTouchOff : Sound::BarButton;
    case Target::ZoomOut:
    case Target::ZoomIn:
    case Target::DialogButton:
    case Target::DialogChoice:
    case Target::DialogField:
    case Target::DialogRows:
        return Sound::Count;
    case Target::Setting:
        return Sound::Check;
    default:
        return Sound::BarButton;
    }
}

// A GamePad button standing in for a toolbar button: the button plays KeyDecide, or KeyInvalid when
// it has nothing to do, and then it acts as a touch would.
void Session::pressKey(Target target)
{
    bool usable = target == Target::Back ? m_state.canGoBack : target == Target::Forward ? m_state.canGoForward
        : target == Target::ZoomOut ? m_state.canZoomOut : target == Target::ZoomIn ? m_state.canZoomIn : true;
    if (m_extras.stateMotion) {
        m_state.keyed = target;
        m_state.keyedAt = nowMs();
        m_state.keyedInvalid = !usable;
        if (m_stateLogs < 24) {
            ++m_stateLogs;
            logLine("state motion: %s pressed from a button, %s", targetName(target), usable ? "KeyDecide" : "KeyInvalid");
        }
        if (target == Target::Back && !usable && !m_limited) {
            m_limited = true;
            m_limitedAnim = browser_ui::Desk::Anim_PrevLimited;
            m_limitedAt = nowMs();
            logLine("state motion: nothing to go back to, the page bounces");
        }
        redraw();
    }
    activate({ target, -1 });
}

void Session::activate(const Hit& hit)
{
    auto& page = current();
    auto& tab = *page.tab;
    if (hit.target != Target::None && hit.target != Target::Page && hit.target != Target::Outside && hit.target != Target::Book) {
        Sound which = activateSound(hit.target, hit.index, indexOf(&page), m_extras.uiSoundsExtra);
        if (which != Sound::Count) {
            sound(which);
            rumble(RumbleKind::Press);
        }
    }
    switch (hit.target) {
    case Target::Close:
        logLine("close");
        SYSLaunchMenu();
        break;
    case Target::Settings:
        if (m_settingsScreen)
            openSettings();
        else
            askLater(ownText("Own_Config_NoSettings"), { stockText("Dialog_Ok") }, nullptr);
        break;
    case Target::Bookmarks:
        // A second tap while the Mii is still hopping or reading is let go, so the book opens once.
        if (m_bookScreen && m_bookOpenAt > 0)
            break;
        // The Mii hops first and the book opens as it lands. The 3D Mii starts reading instead.
        if (m_bookScreen && m_miiFigure >= 0) {
            double now = nowMs();
            m_mii3d->bookButton(now);
            m_bookOpenAt = now + kMiiHopFrames * 1000 / 60;
        } else if (m_bookScreen && m_extras.miiSway && m_mii.width) {
            double now = nowMs();
            m_shell->hopMii(now);
            m_bookOpenAt = now + kMiiHopFrames * 1000 / 60;
        } else if (m_bookScreen)
            openBook();
        break;
    case Target::StartPage:
        load(page, startPage());
        break;
    case Target::PageInfo:
        if (m_extras.infoDialogs) {
            auto form = pageInfoDialog();
            logLine("page info: dialog up, %u rows", static_cast<unsigned>(form.rows.size()));
            askLater(" ", { stockText("Dialog_Ok") }, nullptr, stockText("PageInfo_DialogTitle"), std::move(form));
        } else
            askLater(pageInfo(), { stockText("Dialog_Ok") }, nullptr, stockText("PageInfo_DialogTitle"));
        break;
    case Target::Address:
        // The address to edit, all of it selected, or nothing on the start page.
        m_keyboard = Keyboard::Address;
        {
            Present::Screen::KeyboardLook look { stockText("Keyboard_OkBtn"), true, keyboardCopyPaste(m_extras.copyPaste, KeyboardUse::Address) };
            look.live = look.keysOnly = m_extras.addressKeys;
            look.predict = m_extras.keyboardGuides && !look.keysOnly;
            std::string typed = firstCharacters(m_state.address, kAddressLength);
            if (look.keysOnly) {
                m_state.addressEditing = true;
                m_state.addressTyped = typed;
                m_state.addressMovedAt = nowMs();
                logLine("caret: address field on, caret blinks from each change");
            }
            askKeyboard("address", "none", typed, stockText("TopBar_EnterUrl"), kAddressLength, false, look);
        }
        m_keyboardPage = nullptr;
        m_keyboardNotice = stockText("TvInfo_InputAddr");
        redraw();
        break;
    case Target::StopReload:
        if (page.loading) {
            logPage(page, "stop");
            tab.stop();
        } else {
            logPage(page, "reload");
            tab.reload();
        }
        break;
    case Target::Back:
        if (tab.canGoBack()) {
            logPage(page, "back");
            startFade("Back", browser_ui::Desk::Anim_PrevFadeOut, browser_ui::Desk::Anim_PrevFadeIn);
            tab.goBack();
        }
        break;
    case Target::Forward:
        if (tab.canGoForward()) {
            logPage(page, "forward");
            startFade("Forward", browser_ui::Desk::Anim_NextFadeOut, browser_ui::Desk::Anim_NextFadeIn);
            tab.goForward();
        }
        break;
    case Target::ZoomOut:
        zoomStep(page, -1);
        break;
    case Target::ZoomIn:
        zoomStep(page, 1);
        break;
    case Target::Search:
        if (m_balloonSince >= 0) {
            m_balloonSince = -1;
            m_state.balloon.clear();
            logLine("balloon: down, search tapped");
        }
        m_keyboard = Keyboard::Search;
        openSearchBand();
        {
            // With WordSearch up the keys alone are the keyboard and the band shows what's typed.
            Present::Screen::KeyboardLook look { stockText("Keyboard_SearchBtn"), false, keyboardCopyPaste(m_extras.copyPaste, KeyboardUse::Address) };
            look.live = m_state.search.up;
            look.keysOnly = m_state.search.up && m_extras.keyboardOnly;
            look.predict = m_extras.keyboardGuides && !look.keysOnly;
            askKeyboard("search", "none", "", stockText("Keyboard_SearchGuide"), kSearchLength, false, look);
        }
        m_keyboardPage = nullptr;
        m_keyboardNotice = stockText("TvInfo_Search");
        redraw();
        break;
    case Target::Tabs:
        m_state.tabStrip = !m_state.tabStrip;
        m_stripCloseAt = 0;
        redraw();
        break;
    case Target::StripTab:
        m_state.tabStrip = false;
        m_stripCloseAt = 0;
        switchTab(hit.index);
        redraw();
        break;
    case Target::StripClose:
        closeTab(hit.index);
        break;
    case Target::StripAdd:
        if (m_pages.size() < kMaxTabs) {
            Page& opened = openTab();
            m_state.tabStrip = false;
            m_stripCloseAt = 0;
            switchTab(indexOf(&opened));
            load(opened, startPage());
        }
        break;
    // Bookmarks come later.
    default:
        break;
    }
}

void Session::openBook()
{
    m_state.tabStrip = false;
    m_stripCloseAt = 0;
    m_state.book.open = true;
    m_state.book.chose = false;
    m_bookCursor = -1;
    m_state.book.first = m_extras.bookFirst && !m_bookOpenedLong && longOpening(m_bookmarks.longOpenedAt(), time(nullptr));
    if (m_state.book.first) {
        m_bookOpenedLong = true;
        m_bookmarks.setLongOpenedAt(time(nullptr));
        m_bookmarks.save();
        logLine("bookmarks: opening the long way");
    }
    m_state.book.editing = -1;
    m_state.book.lifted = -1;
    m_state.book.pressed = BookItem::None;
    if (m_mii.width && m_extras.miiSway && m_extras.miiMotion && m_miiFigure < 0) {
        m_shell->openMiiBook(nowMs(), m_state.book.first);
        logLine("mii: book opening, the Mii moves to the book over %d frames, then repeats", m_state.book.first ? 77 : 35);
    }
    fillBook();
    logLine("bookmarks: open at pages %d and %d, %d bookmarks", 2 * m_state.book.spread + 1, 2 * m_state.book.spread + 2, m_bookmarks.count());
    redraw();
}

// chose is for a bookmark or the Start Page, which close the book the way a choice does.
// The curtain closing or opening plain. Closing while the show runs ends it.
void Session::setCurtain(bool closed)
{
    if (m_show.active())
        endCurtainShow("cut short, the curtain changed");
    applyCurtain(closed, closed ? "closed" : "opened");
}

void Session::noteCurtainX(bool held, double now)
{
    if (held && m_xDownAt < 0) {
        m_xDownAt = now;
        logLine("curtain: X down, curtain %s, show %s", m_state.curtain ? "closed" : "open", m_extras.curtainShow ? "on" : "off");
    } else if (!held && m_xDownAt >= 0) {
        logLine("curtain: X up after %.0f ms, curtain %s", now - m_xDownAt, m_state.curtain ? "closed" : "open");
        m_xDownAt = -1;
    }
}

// X held on the closed curtain: the lights swing in and sweep and the drum rolls until X comes up.
void Session::startCurtainShow()
{
    m_show.start(nowMs());
    m_state.curtainShowAt = m_show.startedAt();
    m_state.curtainShowReleasedAt = -1;
    if (m_sounds && m_sounds->loop(Sound::DrumRoll, kDrumRollLoopMs))
        logLine("curtain show: started, %s on voice %u, repeating from %.0f ms, the lights sweep until X comes up", soundName(Sound::DrumRoll), m_sounds->lastVoice(), kDrumRollLoopMs);
    else
        logLine("curtain show: started, no roll to play, the lights sweep until X comes up");
    if (m_curtainTrace)
        traceCurtain(true);
    redraw();
}

// X came up: the roll stops and the hit plays with the drapes opening, the stars flying and the lights
// turning to the middle.
void Session::hitCurtainShow()
{
    double now = nowMs();
    if (!m_show.release(now)) {
        applyCurtain(false, "opened");
        return;
    }
    m_state.curtainShowReleasedAt = m_show.releasedAt();
    if (m_sounds)
        m_sounds->stopLoop();
    double release = (now - m_show.startedAt()) / CurtainShowRun::kFrameMs;
    logLine("curtain show: X up after %.0f ms of show, the roll stops, the hit, the stars and the drapes opening, over at frame %.0f", now - m_show.startedAt(),
        m_show.model().endFrame(release));
    curtainSound(Sound::DrumHit);
    curtainSound(Sound::CurtainOpen);
    applyCurtain(false, "opened on the hit", true);
}

void Session::stepCurtainShow()
{
    if (m_show.step(nowMs()))
        endCurtainShow("over");
}

void Session::endCurtainShow(const char* why)
{
    if (m_sounds)
        m_sounds->stopLoop();
    m_show.cancel();
    m_state.curtainShowAt = -1;
    m_state.curtainShowReleasedAt = -1;
    logLine("curtain show: %s", why);
    if (m_curtainTrace) {
        std::vector<std::string> lines;
        m_curtainTrace->end(nowMs(), lines);
        for (const std::string& line : lines)
            logLine("%s", line.c_str());
    }
    redraw();
}

// A line set per main loop frame of the show, for BISCOTTI_WEB_CURTAIN_TRACE.
void Session::traceCurtain(bool begin)
{
    std::vector<std::string> lines;
    const double now = nowMs();
    if (begin)
        m_curtainTrace->begin(now, m_sounds ? m_sounds->loopRate() : 0, kDrumRollLoopMs, UiSounds::axFrames(), lines);
    else
        m_curtainTrace->frame(now, m_show.frame(now), m_sounds ? m_sounds->loopOffset() : -1, UiSounds::axFrames(), lines);
    for (const std::string& line : lines)
        logLine("%s", line.c_str());
}

// A sound of the curtain or its show, always logged with the voice it went on.
void Session::curtainSound(Sound which)
{
    if (!m_sounds)
        return;
    m_sounds->play(which);
    logLine("curtain: %s on voice %u%s", soundName(which), m_sounds->lastVoice(), m_sounds->lastCut() ? ", cut off one still playing" : "");
}

void Session::applyCurtain(bool closed, const char* how, bool silent)
{
    m_state.curtain = closed;
    m_state.curtainAtRest = false;
    if (!silent)
        curtainSound(closed ? Sound::CurtainClose : Sound::CurtainOpenE);
    logLine("curtain: %s", how);
    redraw();
}

void Session::closeBook(bool chose)
{
    if (m_mii3d && m_state.book.open)
        m_mii3d->bookClosed(nowMs());
    if (m_state.book.open && m_mii.width && m_extras.miiSway && m_extras.miiMotion && m_miiFigure < 0) {
        m_shell->closeMiiBook(nowMs());
        logLine("mii: book closing, the Mii goes back to the toolbar over 25 frames");
    }
    m_state.book.open = false;
    m_bookCursor = -1;
    m_state.book.chose = chose;
    m_state.book.editing = -1;
    m_state.book.lifted = -1;
    m_state.book.pressed = BookItem::None;
    m_bookHoldStart = 0;
    // The console browser keeps the spread in its save, so the book opens there next time too.
    if (m_extras.bookSpread && m_bookmarks.spread() != m_state.book.spread) {
        m_bookmarks.setSpread(m_state.book.spread);
        m_bookmarks.save();
    }
    redraw();
}

void Session::fillBook()
{
    auto& book = m_state.book;
    book.slots.assign(kBookmarkSlots, { });
    for (int slot = 0; slot < kBookmarkSlots; ++slot) {
        const auto& bookmark = m_bookmarks.at(slot);
        if (!bookmark)
            continue;
        auto icon = m_bookIcons.find(bookmark->url);
        book.slots[slot] = { true, bookmark->title.empty() ? firstCharacters(bookmark->url, kAddressLength) : bookmark->title,
            icon == m_bookIcons.end() ? nullptr : icon->second };
    }
    // The add button goes by the page showing: a web address the book can hold, not in it yet,
    // with room left.
    auto& page = current();
    std::string url = isStartPage(page.address) ? std::string() : page.address;
    bool web = !url.compare(0, 7, "http://") || !url.compare(0, 8, "https://");
    book.addTitle = page.title.empty() ? firstCharacters(url, kAddressLength) : page.title;
    book.addIcon = page.icon;
    if (m_bookmarks.full())
        book.add = BookAdd::Full;
    else if (!web || characters(url) > kAddressLength)
        book.add = BookAdd::InvalidUrl;
    else if (m_bookmarks.find(url) >= 0)
        book.add = BookAdd::SameUrl;
    else
        book.add = BookAdd::Add;
}

void Session::bookInput(const VPADStatus& status, uint32_t pressed, const Touch& touch)
{
    auto& book = m_state.book;
    switch (touch.phase) {
    case Touch::Phase::Began:
        m_touchTarget = m_shell->hit(touch.x, touch.y);
        m_bookCursor = -1;
        m_bookHoldStart = m_touchTarget.book == BookItem::Bookmark ? nowMs() : 0;
        m_bookSwipeFrom = m_shell->bookSide(touch.x, touch.y);
        m_bookSwiped = false;
        break;
    case Touch::Phase::Moved:
        if (book.lifted < 0 && book.editing < 0 && m_extras.bookSwipe && !m_bookSwiped && touch.dragged) {
            int turn = BookTurn::swipe(m_bookSwipeFrom, touch.x - touch.startX, touch.y - touch.startY, m_bookSwipePx);
            if (turn) {
                // The touch is done with whatever it went down on: no pick-up, no press, no tap at the end.
                m_bookSwiped = true;
                m_touchTarget = { };
                m_bookHoldStart = 0;
                int spread = BookTurn::turned(book.spread, turn, kBookmarkPages / 2);
                logLine("bookmarks: swipe %d,%d to %d,%d turns %s%s", touch.startX, touch.startY, touch.x, touch.y, turn < 0 ? "back" : "forward",
                    spread == book.spread ? ", already at the end" : "");
                if (spread != book.spread) {
                    sound(Sound::PageTurn);
                    book.spread = spread;
                    logLine("bookmarks: pages %d and %d", 2 * spread + 1, 2 * spread + 2);
                    redraw();
                }
                break;
            }
        }
        if (m_bookSwiped)
            break;
        if (book.lifted >= 0) {
            book.liftX = touch.x;
            book.liftY = touch.y;
            // Resting on a page's tab turns to the next page that way, once each time it gets there.
            auto over = m_shell->hit(touch.x, touch.y);
            bool onTab = over.book == BookItem::TurnBack || over.book == BookItem::TurnForward;
            if (onTab && m_bookTabReady) {
                m_bookTabReady = false;
                book.spread = std::clamp(book.spread + (over.book == BookItem::TurnBack ? -1 : 1), 0, kBookmarkPages / 2 - 1);
                sound(Sound::PageTurn);
                logLine("bookmarks: pages %d and %d, carrying a bookmark", 2 * book.spread + 1, 2 * book.spread + 2);
            } else if (!onTab)
                m_bookTabReady = true;
            redraw();
        } else if (touch.dragged)
            m_bookHoldStart = 0;
        break;
    case Touch::Phase::Ended:
        if (book.lifted >= 0)
            dropBookmark(touch.x, touch.y);
        else {
            // Why a touch that went down on a bookmark didn't pick it up.
            if (m_touchTarget.book == BookItem::Bookmark) {
                double held = nowMs() - m_touchDownAt;
                if (book.editing >= 0)
                    logLine("bookmarks: slot %d not picked up, the edit dialog is up for slot %d", m_touchTarget.index, book.editing);
                else if (touch.dragged)
                    logLine("bookmarks: slot %d not picked up, the touch moved %d px, past the %d px slop, %.0f ms in", m_touchTarget.index,
                        m_touchFarthest, m_tapSlop, held);
                else
                    logLine("bookmarks: slot %d not picked up, held %.0f ms of the %.0f a pick-up takes", m_touchTarget.index, held, kBookHold);
            }
            auto release = m_shell->hit(touch.x, touch.y);
            if (release.book != BookItem::None && release.book == m_touchTarget.book && release.index == m_touchTarget.index)
                bookActivate(release);
        }
        m_bookHoldStart = 0;
        break;
    case Touch::Phase::None:
        break;
    }
    // A finger that rests on a bookmark picks it up.
    if (m_touching && book.lifted < 0 && m_bookHoldStart > 0 && nowMs() - m_bookHoldStart >= kBookHold && book.editing < 0) {
        book.lifted = m_touchTarget.index;
        book.liftX = m_touchX;
        book.liftY = m_touchY;
        m_bookHoldStart = 0;
        m_bookTabReady = true;
        logLine("bookmarks: picked up slot %d", book.lifted);
        if (m_extras.uiSoundsExtra)
            sound(Sound::BookmarkPickup);
        redraw();
    }
    // What the finger holds shows pressed while it stays on it.
    BookItem held = BookItem::None;
    int heldSlot = -1;
    if (m_touching && m_touchMode == Mode::Book && book.lifted < 0) {
        auto now = m_shell->hit(m_touchX, m_touchY);
        if (now.book == m_touchTarget.book && now.index == m_touchTarget.index && now.book != BookItem::Blank) {
            held = now.book;
            heldSlot = now.index;
        }
    }
    // The D-pad's cursor shows as a held bookmark does, while no finger is on the book.
    if (held == BookItem::None && m_extras.padNav && m_bookCursor - 2 * kBookRows * book.spread >= 0 && m_bookCursor - 2 * kBookRows * book.spread < kBookSlotsShown
        && book.lifted < 0 && book.editing < 0 && !m_touching) {
        held = BookItem::Bookmark;
        heldSlot = m_bookCursor;
    }
    if (held != book.pressed || heldSlot != book.pressedSlot) {
        book.pressed = held;
        book.pressedSlot = heldSlot;
        redraw();
    }

    if (book.editing >= 0) {
        // The edit dialog's one button, Done, takes A and B.
        if (pressed & (VPAD_BUTTON_A | VPAD_BUTTON_B))
            finishEdit();
        return;
    }
    if (m_extras.padNav && book.lifted < 0) {
        int across = ((status.trigger & VPAD_BUTTON_RIGHT) ? 1 : 0) - ((status.trigger & VPAD_BUTTON_LEFT) ? 1 : 0);
        int down = ((status.trigger & VPAD_BUTTON_DOWN) ? 1 : 0) - ((status.trigger & VPAD_BUTTON_UP) ? 1 : 0);
        if (across || down)
            moveBookCursor(across, down);
        int local = m_bookCursor - 2 * kBookRows * book.spread;
        if ((pressed & VPAD_BUTTON_A) && local >= 0 && local < kBookSlotsShown && m_bookCursor < static_cast<int>(book.slots.size()) && book.slots[m_bookCursor].used) {
            logLine("bookmarks: A on slot %d", m_bookCursor);
            bookActivate({ Target::Book, m_bookCursor, BookItem::Bookmark });
            return;
        }
    }
    if (pressed & (VPAD_BUTTON_B | VPAD_BUTTON_Y)) {
        // The bar's Back takes the press.
        book.keyed = BookItem::Back;
        book.keyedAt = nowMs();
        closeBook(false);
    } else if ((pressed & VPAD_BUTTON_PLUS) && m_historyScreen)
        openHistory();
    else if (pressed & VPAD_BUTTON_L)
        bookActivate({ Target::Book, -1, BookItem::TurnBack });
    else if (pressed & VPAD_BUTTON_R)
        bookActivate({ Target::Book, -1, BookItem::TurnForward });
}

// A D-pad press: the cursor goes along the spread's bookmarks, and the first press lands on the first one.
void Session::moveBookCursor(int across, int down)
{
    const auto& book = m_state.book;
    int base = 2 * kBookRows * book.spread;
    std::vector<bool> used;
    for (int local = 0; local < kBookSlotsShown; ++local) {
        int slot = base + local;
        used.push_back(slot < static_cast<int>(book.slots.size()) && book.slots[slot].used);
    }
    int to = bookCursorStep(used, m_bookCursor - base, across, down);
    if (to < 0 || base + to == m_bookCursor)
        return;
    m_bookCursor = base + to;
    logLine("bookmarks: cursor on slot %d", m_bookCursor);
    redraw();
}

void Session::bookActivate(const Hit& hit)
{
    auto& book = m_state.book;
    // A button used goes on from Select to Decide. A turn tab, and an add button with nothing to add, have none.
    if (hit.book != BookItem::None && hit.book != BookItem::Blank && hit.book != BookItem::TurnBack && hit.book != BookItem::TurnForward
        && !(hit.book == BookItem::Add && book.add != BookAdd::Add)) {
        book.decided = hit.book;
        book.decidedSlot = hit.index;
        book.decidedAt = nowMs();
    }
    switch (hit.book) {
    case BookItem::Bookmark: {
        sound(Sound::Decide);
        const auto& bookmark = m_bookmarks.at(hit.index);
        if (!bookmark)
            break;
        m_bookmarks.visit(hit.index, time(nullptr));
        m_bookmarks.save();
        logLine("bookmarks: opened slot %d, score %u", hit.index, static_cast<unsigned>(bookmark->score));
        closeBook(true);
        load(current(), bookmark->url);
        break;
    }
    case BookItem::Edit: {
        const auto& bookmark = m_bookmarks.at(hit.index);
        if (!bookmark)
            break;
        book.editing = hit.index;
        book.editTitle = bookmark->title;
        book.editUrl = bookmark->url;
        logLine("bookmarks: editing slot %d", hit.index);
        auto icon = m_bookIcons.find(bookmark->url);
        book.editIcon = icon == m_bookIcons.end() ? nullptr : icon->second;
        redraw();
        break;
    }
    case BookItem::TurnBack:
    case BookItem::TurnForward: {
        int spread = std::clamp(book.spread + (hit.book == BookItem::TurnBack ? -1 : 1), 0, kBookmarkPages / 2 - 1);
        if (spread != book.spread) {
            sound(Sound::PageTurn);
            book.spread = spread;
            logLine("bookmarks: pages %d and %d", 2 * spread + 1, 2 * spread + 2);
            redraw();
        }
        break;
    }
    case BookItem::StartPage:
        sound(Sound::Decide);
        closeBook(true);
        load(current(), startPage());
        break;
    case BookItem::Back:
        sound(Sound::Finish);
        closeBook(false);
        break;
    case BookItem::Add: {
        if (book.add != BookAdd::Add)
            break;
        auto& page = current();
        int slot = m_bookmarks.add({ page.title, page.address });
        sound(slot >= 0 ? Sound::BookmarkSet : Sound::Error);
        if (slot < 0)
            break;
        if (page.icon) {
            m_bookmarks.setIcon(page.address, page.icon->pixels.data(), page.icon->width, page.icon->height);
            m_bookIcons[page.address] = page.icon;
        }
        m_bookmarks.save();
        // The book turns to where the new one went.
        book.spread = slot / (2 * kBookmarksPerPage);
        logLine("bookmarks: added slot %d, %d bookmarks", slot, m_bookmarks.count());
        fillBook();
        book.event = BookEvent::Add;
        book.eventSlot = slot;
        book.eventAt = nowMs();
        redraw();
        break;
    }
    case BookItem::EditDelete: {
        int slot = book.editing;
        if (slot < 0) {
            logLine("bookmarks: delete does nothing, no slot is being edited");
            break;
        }
        BookEntry gone = static_cast<size_t>(slot) < book.slots.size() ? book.slots[slot] : BookEntry { };
        if (const auto& bookmark = m_bookmarks.at(slot)) {
            std::string url = bookmark->url;
            m_bookmarks.remove(slot);
            sound(Sound::BookmarkUnset);
            if (m_bookmarks.find(url) < 0)
                m_bookIcons.erase(url);
        }
        m_bookmarks.save();
        logLine("bookmarks: deleted slot %d, %d bookmarks", slot, m_bookmarks.count());
        book.editing = -1;
        fillBook();
        if (gone.used) {
            book.event = BookEvent::Delete;
            book.eventSlot = slot;
            book.eventAt = nowMs();
            book.eventEntry = gone;
        }
        redraw();
        break;
    }
    case BookItem::EditTitle:
        showKeyboard(Keyboard::BookmarkTitle, firstCharacters(book.editTitle, kBookmarkTitleLength), "");
        break;
    case BookItem::EditUrl:
        showKeyboard(Keyboard::BookmarkUrl, firstCharacters(book.editUrl, kAddressLength), stockText("TopBar_EnterUrl"));
        break;
    case BookItem::EditDone:
        sound(Sound::Finish);
        finishEdit();
        break;
    case BookItem::Blank:
    case BookItem::None:
        break;
    }
}

// Keeps what the edit dialog holds and puts it away.
void Session::finishEdit()
{
    auto& book = m_state.book;
    int slot = book.editing;
    book.editing = -1;
    const auto& bookmark = slot >= 0 ? m_bookmarks.at(slot) : std::optional<Bookmark> { };
    if (bookmark && (bookmark->title != book.editTitle || bookmark->url != book.editUrl)) {
        std::string oldURL = bookmark->url;
        m_bookmarks.update(slot, { book.editTitle, book.editUrl });
        m_bookmarks.save();
        auto icon = m_bookIcons.find(oldURL);
        if (icon != m_bookIcons.end() && oldURL != book.editUrl) {
            // An address with an icon already keeps its own, as it does on the card.
            auto& kept = m_bookIcons[book.editUrl];
            if (!kept)
                kept = icon->second;
            if (m_bookmarks.find(oldURL) < 0)
                m_bookIcons.erase(oldURL);
        }
        logLine("bookmarks: edited slot %d,%s%s", slot, bookmark->title != book.editTitle ? " renamed" : "",
            bookmark->url != book.editUrl ? " new URL" : "");
    } else
        logLine("bookmarks: done editing slot %d, %s", slot, bookmark ? "nothing changed" : "that slot is empty now");
    fillBook();
    redraw();
}

// Puts the bookmark being moved down where the finger let go: on a slot of the pages showing, or
// back where it was anywhere else.
void Session::dropBookmark(int x, int y)
{
    auto& book = m_state.book;
    int from = std::exchange(book.lifted, -1);
    auto over = m_shell->hit(x, y);
    bool onSlot = over.book == BookItem::Bookmark || over.book == BookItem::Edit || over.book == BookItem::Blank;
    // The bookmark sets down where it landed, or back in its slot, over SortEnd.
    book.event = BookEvent::SortEnd;
    book.eventSlot = from;
    book.eventAt = nowMs();
    if (onSlot && over.index >= 0 && over.index != from) {
        if (m_bookmarks.move(from, over.index)) {
            book.eventSlot = over.index;
            m_bookmarks.save();
            logLine("bookmarks: moved slot %d to %d", from, over.index);
        } else {
            logWarning("bookmarks: slot %d can't go to %d, that page is full", from, over.index);
            askLater(stockText("Bookmark_CannotInsertItem"), { stockText("Dialog_Ok") }, nullptr);
        }
    } else
        logLine("bookmarks: slot %d dropped back where it was, let go on %s%s at %d,%d", from, onSlot ? "its own slot" : bookItemName(over.book),
            onSlot ? "" : " (not a slot)", x, y);
    fillBook();
    redraw();
}

// The pages visited are kept as each one finishes loading. A page that's already on top within 30 s, a reload or a
// load that finishes twice, only has its time moved, so the file isn't written again.
void Session::recordHistory(const Page& page)
{
    if (!m_historyScreen)
        return;
    // The load that failed and the error page shown for it both finish with the failed address.
    if (!page.failedURL.empty() || historyErrorTitle(page.title))
        return;
    int64_t now = time(nullptr);
    const auto& entries = m_historyList.entries();
    std::string stored = historyStoredUrl(page.address);
    bool again = !stored.empty() && !entries.empty() && entries.front().url == stored && now - entries.front().time < 30;
    if (!m_historyList.add(page.address, page.title, now))
        return;
    if (!again && !m_historyList.save())
        logLine("history: history.txt not written");
    if (m_state.history.open)
        fillHistory();
}

void Session::openHistory()
{
    logLine("history: open, %u pages", static_cast<unsigned>(m_historyList.entries().size()));
    closeBook(false);
    auto& view = m_state.history;
    view = { };
    view.open = true;
    fillHistory();
    redraw();
}

// toBook goes back to the bookmark book it was opened from, else to the page.
void Session::closeHistory(bool toBook)
{
    logLine("history: closed");
    m_state.history = { };
    m_historyHoldStart = 0;
    if (toBook) {
        // The 3D Mii reads from the bookmarks button, and the book it comes back to has no hop to wait for.
        if (m_bookScreen && m_mii3d && m_miiFigure >= 0)
            m_mii3d->bookButton(nowMs());
        openBook();
    }
    redraw();
}

// The list's rows from the kept pages, with the scroll and the cursor kept inside them.
void Session::fillHistory()
{
    auto& view = m_state.history;
    int zone = wiiu_clock_zone_minutes();
    auto rows = std::make_shared<std::vector<HistoryRow>>(historyRows(m_historyList.entries(), time(nullptr), zone, StartClockFormat::active()));
    float height = historyLayout(*rows).height;
    float most = std::max(0.0f, height + 16 - HistoryScreen::kViewport);
    view.scroll = std::clamp(view.scroll, 0.0f, most);
    if (view.cursor >= static_cast<int>(rows->size()) || (view.cursor >= 0 && (*rows)[view.cursor].heading))
        view.cursor = -1;
    view.rows = std::move(rows);
}

void Session::historyInput(const VPADStatus& status, uint32_t pressed, const Touch& touch)
{
    auto& view = m_state.history;
    switch (touch.phase) {
    case Touch::Phase::Began:
        m_touchTarget = m_shell->hit(touch.x, touch.y);
        m_historyDragY = touch.y;
        m_historyDragScroll = view.scroll;
        m_historyHoldStart = m_touchTarget.history == HistoryItem::Row ? nowMs() : 0;
        m_scrollSounds.start(view.scroll);
        break;
    case Touch::Phase::Moved: {
        // A drag that starts in the list scrolls it, and one on the bar moves the thumb with the finger.
        auto from = m_touchTarget.history;
        if (touch.dragged)
            m_historyHoldStart = 0;
        float scroll = view.scroll;
        if (touch.dragged && from == HistoryItem::ScrollBar)
            scroll = barDragScroll(m_historyDragScroll, touch.y - m_historyDragY, m_shell->historyBarTravel(), m_shell->historyScroll());
        else if (touch.dragged && from != HistoryItem::None && from != HistoryItem::Back && from != HistoryItem::Clear)
            scroll = std::clamp(m_historyDragScroll - (touch.y - m_historyDragY), 0.0f, m_shell->historyScroll());
        if (scroll != view.scroll) {
            scrollSound(view.scroll, scroll, m_shell->historyScroll(), Sound::ScrollEnd);
            view.scroll = scroll;
            redraw();
        }
        break;
    }
    case Touch::Phase::Ended: {
        auto release = m_shell->hit(touch.x, touch.y);
        if (!touch.dragged && release.history != HistoryItem::None && release.history == m_touchTarget.history && release.historyRow == m_touchTarget.historyRow)
            historyActivate(release.history, release.historyRow);
        m_historyHoldStart = 0;
        break;
    }
    case Touch::Phase::None:
        break;
    }
    // A finger that rests on a row asks to remove it, and the release after it does nothing more.
    if (m_touching && m_touchMode == Mode::History && m_historyHoldStart > 0 && nowMs() - m_historyHoldStart >= kHistoryHold && m_touchTarget.historyRow >= 0
        && view.rows && static_cast<size_t>(m_touchTarget.historyRow) < view.rows->size()) {
        const HistoryRow& row = (*view.rows)[m_touchTarget.historyRow];
        m_historyHoldStart = 0;
        m_touchTarget = { };
        if (!row.heading)
            askRemoveHistory(row.url);
    }
    // What the finger holds shows pressed while it stays on it, until it drags.
    HistoryItem held = HistoryItem::None;
    int heldRow = -1;
    if (m_touching && m_touchMode == Mode::History) {
        auto from = m_touchTarget.history;
        if (from == HistoryItem::ScrollBar)
            held = from;
        else if (!touch.dragged && (from == HistoryItem::Back || from == HistoryItem::Clear || from == HistoryItem::Row)) {
            auto now = m_shell->hit(m_touchX, m_touchY);
            if (now.history == from && now.historyRow == m_touchTarget.historyRow) {
                held = from;
                heldRow = now.historyRow;
            }
        }
    }
    if (held != view.pressed || heldRow != view.pressedRow) {
        view.pressed = held;
        view.pressedRow = heldRow;
        redraw();
    }
    if (!view.rows)
        return;
    // The left stick scrolls the list the way a drag does, while no finger is on it.
    if (m_extras.padNav) {
        double frames = navFrames();
        double stickX;
        double stickY;
        stickPosition(status.leftStick, stickX, stickY);
        if (stickY && !m_touching) {
            float scroll = stickScrolled(view.scroll, stickY, frames, m_shell->historyScroll());
            if (scroll != view.scroll) {
                scrollSound(view.scroll, scroll, m_shell->historyScroll(), Sound::ScrollEnd);
                view.scroll = scroll;
                redraw();
            }
        }
    }
    const auto& shownRows = *view.rows;
    auto shownLayout = historyLayout(shownRows);
    // A cursor a drag or the stick scrolled away from isn't the one a press moves or opens: the first press brings it to the
    // first page showing, and A and Y leave a row that isn't on screen alone.
    bool cursorShown = view.cursor >= 0 && (!m_extras.padNav || historyRowShown(shownLayout, shownRows, view.cursor, view.scroll, HistoryScreen::kViewport));
    // The D-pad's cursor moves over the pages, not the headings, and the list follows it.
    int step = (pressed & VPAD_BUTTON_DOWN) ? 1 : (pressed & VPAD_BUTTON_UP) ? -1 : 0;
    if (step && m_extras.padNav && !cursorShown) {
        int first = historyCursorShown(shownLayout, shownRows, -1, view.scroll, HistoryScreen::kViewport);
        if (first >= 0) {
            logLine("history: the cursor %s, the first page showing, row %d", view.cursor >= 0 ? "was scrolled away from and goes to" : "starts at", first);
            view.cursor = first;
            cursorShown = true;
            redraw();
        }
        step = 0;
    }
    if (step) {
        const auto& rows = *view.rows;
        int to = view.cursor < 0 ? historyStep(rows, step > 0 ? -1 : static_cast<int>(rows.size()), step) : historyStep(rows, view.cursor, step);
        if (to >= 0) {
            view.cursor = to;
            auto layout = historyLayout(rows);
            float scroll = historyScrollTo(layout, rows, to, view.scroll, HistoryScreen::kViewport - 16);
            // A heading right above the first page of a day comes into view with it.
            if (to > 0 && rows[to - 1].heading)
                scroll = historyScrollTo(layout, rows, to - 1, scroll, HistoryScreen::kViewport - 16);
            scrollSound(view.scroll, scroll, m_shell->historyScroll(), Sound::ScrollEnd);
            view.scroll = scroll;
            redraw();
        }
    }
    if ((pressed & VPAD_BUTTON_A) && cursorShown)
        historyActivate(HistoryItem::Row, view.cursor);
    if ((pressed & VPAD_BUTTON_Y) && cursorShown && !(*view.rows)[view.cursor].heading)
        askRemoveHistory((*view.rows)[view.cursor].url);
    if (pressed & VPAD_BUTTON_PLUS)
        historyActivate(HistoryItem::Clear, -1);
    if (pressed & VPAD_BUTTON_B)
        historyActivate(HistoryItem::Back, -1);
}

void Session::historyActivate(HistoryItem item, int row)
{
    auto& view = m_state.history;
    if (item == HistoryItem::None || item == HistoryItem::ScrollArea || item == HistoryItem::ScrollBar)
        return;
    if (m_extras.uiSoundsExtra)
        uiSound(item == HistoryItem::Back ? Sound::Cancel : item == HistoryItem::Clear ? Sound::BarButton : Sound::Decide);
    view.decided = item;
    view.decidedRow = row;
    view.decidedAt = nowMs();
    switch (item) {
    case HistoryItem::Back:
        closeHistory(true);
        break;
    case HistoryItem::Clear:
        askClearHistory();
        break;
    case HistoryItem::Row: {
        if (!view.rows || row < 0 || static_cast<size_t>(row) >= view.rows->size() || (*view.rows)[row].heading)
            break;
        std::string url = (*view.rows)[row].url;
        logLine("history: opened %s", forLog(url).c_str());
        closeHistory(false);
        load(current(), url);
        break;
    }
    default:
        break;
    }
}

void Session::askRemoveHistory(const std::string& url)
{
    askLater(ownText("Own_History_RemovePage"), { stockText("Dialog_CancelBtn"), ownText("Own_Dialog_RemoveBtn") }, [this, url](int answer) {
        if (answer != 1)
            return;
        int at = m_historyList.find(url);
        if (at < 0)
            return;
        m_historyList.remove(static_cast<size_t>(at));
        bool saved = m_historyList.save();
        logLine("history: removed one page, %u left%s", static_cast<unsigned>(m_historyList.entries().size()), saved ? "" : ", history.txt not written");
        fillHistory();
        redraw();
    });
}

void Session::askClearHistory()
{
    if (m_historyList.entries().empty()) {
        askLater(ownText("Own_History_NoPages"), { stockText("Dialog_Ok") }, nullptr);
        return;
    }
    askLater(ownText("Own_History_DeleteAll"), { stockText("Dialog_CancelBtn"), ownText("Own_Dialog_DeleteBtn") }, [this](int answer) {
        if (answer != 1)
            return;
        size_t count = m_historyList.entries().size();
        m_historyList.clear();
        bool saved = m_historyList.save();
        clearBrowsingTraces();
        logLine("history: cleared, %u pages deleted%s", static_cast<unsigned>(count), saved ? "" : ", history.txt not written");
        m_state.history.scroll = 0;
        m_state.history.cursor = -1;
        fillHistory();
        redraw();
    });
}

void Session::openSettings()
{
    m_state.tabStrip = false;
    m_stripCloseAt = 0;
    logLine("settings: open");
    showSettingsPage(SettingsPage::Main);
}

// Shows a page with what's kept: the proxy page starts from the kept proxy, and leaving it drops
// what wasn't confirmed.
void Session::showSettingsPage(SettingsPage page)
{
    const auto& values = m_settings.values();
    auto& view = m_state.settings;
    // Main's scroll is kept while the proxy or logins page is up, for the way back.
    SettingsPage before = view.page;
    if (before == SettingsPage::Main)
        m_settingsMainScroll = view.scroll;
    m_settingsCursor = SettingsItem::None;
    view = { };
    view.page = page;
    view.engine = values.engine;
    view.userAgentName = userAgentName(m_userAgent);
    view.version = ownText("Own_Config_Version", { BISCOTTI_WEB_VERSION, BISCOTTI_WEB_COMMIT });
    view.useProxy = values.proxy.use;
    view.proxyServer = values.proxy.server;
    view.proxyPort = values.proxy.port;
    view.useProxyAuthentication = values.proxy.useAuthentication;
    view.proxyUser = values.proxy.user;
    view.proxyPassword = values.proxy.password;
    view.loginsOn = m_extras.savedLogins;
    view.saveLogins = values.saveLogins;
    poseAdBlockRow();
    if (page == SettingsPage::Main && before != SettingsPage::None && before != SettingsPage::Main && m_extras.settingsBack) {
        view.scroll = m_settingsMainScroll;
        logLine("settings: back at Main, scrolled to %.0f", m_settingsMainScroll);
    }
    redraw();
}

ProxyFields Session::keptProxyFields() const
{
    const auto& proxy = m_settings.values().proxy;
    return { proxy.use, proxy.server, proxy.port, proxy.useAuthentication, proxy.user, proxy.password };
}

// Back from the proxy or logins page: what was typed is thrown away, so with a change in it this asks first.
void Session::settingsBack()
{
    const auto& view = m_state.settings;
    bool proxy = view.page == SettingsPage::Proxy;
    bool changed = proxy ? settingsBackAsks({ view.useProxy, view.proxyServer, view.proxyPort, view.useProxyAuthentication, view.proxyUser, view.proxyPassword }, keptProxyFields())
                         : view.saveLogins != m_settings.values().saveLogins;
    if (!m_extras.settingsBack || !changed) {
        showSettingsPage(SettingsPage::Main);
        return;
    }
    logLine("settings: Back from %s with changes, asking", proxy ? "Proxy" : "User Names and Passwords");
    askLater(ownText("Own_Config_DiscardChanges"), { stockText("Dialog_CancelBtn"), ownText("Own_Dialog_DiscardBtn") }, [this, proxy](int answer) {
        auto page = m_state.settings.page;
        if (answer != 1 || page != (proxy ? SettingsPage::Proxy : SettingsPage::Passwords)) {
            logLine("settings: the changes stay");
            return;
        }
        logLine("settings: changes discarded");
        showSettingsPage(SettingsPage::Main);
    });
}

void Session::poseAdBlockRow()
{
    auto& view = m_state.settings;
    bool decides = m_adBlockSwitch != AdBlockSwitch::Settings;
    bool downloading = m_adLists && m_adLists->running();
    view.blockAds = adBlockWanted(m_adBlockSwitch, m_settings.values().blockAds);
    // BISCOTTI_WEB_ADBLOCK=1 or off decides, so the check shows grayed.
    view.blockAdsUsable = adBlockRowUsable(AdBlockRow::BlockAds, view.blockAds, downloading, decides);
    view.updateListUsable = adBlockRowUsable(AdBlockRow::UpdateList, view.blockAds, downloading, decides);
    view.blockTrackers = m_settings.values().blockTrackers;
    view.blockTrackersUsable = adBlockRowUsable(AdBlockRow::BlockTrackers, view.blockAds, downloading, decides);
    AdListStatus status;
    if (downloading) {
        status.downloading = true;
        m_adLists->progress(status.downloadingTitle, status.received, status.total);
    }
    status.error = m_adListError;
    for (const char* name : { kEasyList.name, kEasyPrivacy.name }) {
        bool joined = name == kEasyList.name || m_settings.values().blockTrackers;
        if (const AdListMeta* meta = findAdListMeta(m_adListMeta, name); meta && joined)
            status.lists.push_back(*meta);
    }
    status.ownList = status.lists.empty() && adBlockUsable(m_adList);
    if (!status.downloading && status.error.empty() && (m_adList == AdListState::Loading || m_adList == AdListState::Failed
            || m_adList == AdListState::TooBig || m_adList == AdListState::NotAList))
        view.blockAdsNote = adBlockNote(m_adBlockOn, m_adList, 0);
    else
        view.blockAdsNote = adListStatusLine(status);
}

void Session::startAdBlock()
{
    m_adBlockSwitch = adBlockSwitch(getenv("BISCOTTI_WEB_ADBLOCK"));
    uint64_t size = 0;
    std::string listPath = std::string(kDataDir) + "/" + kAdBlockListName;
    wiiu_recover_file(listPath.c_str());
    m_adList = checkAdList(listPath, size);
    const char* state = m_adList == AdListState::Missing ? "not there"
        : m_adList == AdListState::TooBig                ? "over the bound, not used"
        : m_adList == AdListState::NotAList               ? "not a filter list, not used"
        : m_adList == AdListState::Failed                 ? "not readable"
                                                          : "there";
    std::string metaText;
    std::string metaPath = std::string(kDataDir) + "/" + kAdListFolder + "/" + kAdListMetaName;
    wiiu_recover_file(metaPath.c_str());
    if (Present::readFile(metaPath, metaText, SIZE_MAX))
        m_adListMeta = parseAdListMeta(metaText);
    logLine("adblock: %s %s, %llu bytes of at most %llu, %zu downloaded lists; %s", kAdBlockListName, state, static_cast<unsigned long long>(size),
        static_cast<unsigned long long>(kAdBlockListMaxBytes), m_adListMeta.size(),
        m_adBlockSwitch == AdBlockSwitch::On ? "BISCOTTI_WEB_ADBLOCK=1 turns it on"
            : m_adBlockSwitch == AdBlockSwitch::Off ? "BISCOTTI_WEB_ADBLOCK=off turns it off"
                                                    : "Block Ads in Settings decides, BISCOTTI_WEB_ADBLOCK=1|off overrides");
    applyAdBlock();
    // A list past its own expiry, or a missing one with Block Ads on, gets one check in the background
    // this start, once the link is up.
    const AdListMeta* easy = findAdListMeta(m_adListMeta, kEasyList.name);
    bool wanted = adBlockWanted(m_adBlockSwitch, m_settingsScreen && m_settings.values().blockAds);
    if (adBlockStartCheck(wanted, adBlockUsable(m_adList), m_adList == AdListState::Missing, easy, static_cast<int64_t>(time(nullptr))))
        m_adListRefreshWaiting = true;
}

void Session::applyAdBlock()
{
    bool want = adBlockWanted(m_adBlockSwitch, m_settingsScreen && m_settings.values().blockAds) && adBlockUsable(m_adList);
    if (!adBlockWanted(m_adBlockSwitch, m_settingsScreen && m_settings.values().blockAds) && m_adLists && m_adLists->running()) {
        m_adLists->cancel();
        logLine("adblock: Block Ads off, the download stops");
    }
    if (want == m_adBlockOn)
        return;
    m_adBlockOn = want;
    if (!want) {
        Biscotti::setAdFilterList("");
        m_adList = AdListState::Usable;
        logLine("adblock: off, the filter's memory handed back, heap %.1f MiB", heapInUse());
        return;
    }
    loadAdFilter();
}

void Session::loadAdFilter()
{
    m_adList = AdListState::Loading;
    double asked = nowMs();
    double heapBefore = heapInUse();
    Biscotti::setAdFilterListInBackground(std::string(kDataDir) + "/" + kAdBlockListName, [this, asked, heapBefore](const std::string& what) {
        // A list turned off, or asked for again, while it was read is dropped here.
        if (!m_adBlockOn || !what.compare(0, 7, "dropped"))
            return;
        bool loaded = !what.compare(0, 6, "parsed") || !what.compare(0, 14, "from the cache") || !what.compare(0, 10, "serialized");
        m_adList = loaded ? AdListState::Loaded : AdListState::Failed;
        logLine("adblock: %s; ready %.0f ms after asking, heap %.1f MiB, %+.1f MiB", what.c_str(), nowMs() - asked, heapInUse(),
            heapInUse() - heapBefore);
        if (m_state.settings.page == SettingsPage::Main) {
            poseAdBlockRow();
            redraw();
        }
    });
}

void Session::startAdListUpdate(const char* why, bool fetch)
{
    if (!m_adLists) {
        AdListFetchOptions options;
        options.caFile = Biscotti::trustRootsFile();
        options.userAgent = Biscotti::defaultUserAgent();
        options.save = [](const std::string& path, const std::string& data) { return !wiiu_save_file(path.c_str(), data.data(), data.size()); };
        options.pickProxy = [proxies = m_fetchProxy](std::string& proxy, bool& consoleProxy) {
            unsigned seen = 0;
            FetchProxy chosen;
            if (!proxies->changed(seen, chosen))
                return;
            proxy = chosen.url;
            consoleProxy = chosen.console;
        };
        m_adLists = std::make_unique<AdListUpdater>(std::move(options), std::string(kDataDir));
    }
    AdListPlan plan;
    plan.meta = m_adListMeta;
    plan.now = static_cast<int64_t>(time(nullptr));
    for (const AdListSource* source : { &kEasyList, &kEasyPrivacy }) {
        if (source == &kEasyPrivacy && !m_settings.values().blockTrackers)
            continue;
        plan.join.push_back(source->name);
        // Without fetch, only a list that isn't there yet comes down.
        if (!fetch && findAdListMeta(m_adListMeta, source->name))
            continue;
        const char* url = getenv(source->urlSwitch);
        plan.fetch.push_back({ *source, url && *url ? url : source->url, true });
    }
    if (!m_adLists->start(std::move(plan))) {
        if (!m_adLists->running())
            logWarning("adblock: %s, but the update's thread didn't start", why);
        return;
    }
    m_adListError.clear();
    logLine("adblock: %s, %s", why, fetch ? "checking the lists" : "putting adblock.txt together");
}

void Session::runAdLists()
{
    if (m_adListRefreshWaiting && !(m_adLists && m_adLists->running()) && nowMs() - m_adListLinkAsked > 10000) {
        m_adListLinkAsked = nowMs();
        bool wanted = adBlockWanted(m_adBlockSwitch, m_settingsScreen && m_settings.values().blockAds);
        if (wanted && Biscotti::linkUp()) {
            m_adListRefreshWaiting = false;
            m_adListRefreshed = true;
            startAdListUpdate(m_adBlockOn ? "the list is past its expiry" : "Block Ads on with no list", true);
        } else if (!wanted)
            m_adListRefreshWaiting = false;
    }
    if (!m_adLists)
        return;
    AdListReport report;
    if (!m_adLists->take(report)) {
        // The row says how far the download is, so it's posed when that has moved, four times a second at most.
        if (m_adLists->running() && m_state.settings.page == SettingsPage::Main && nowMs() - m_adListShownAt >= kAdListRowMs) {
            std::string title;
            uint64_t received = 0;
            uint64_t total = 0;
            m_adLists->progress(title, received, total);
            if (title != m_adListShownTitle || received != m_adListShownReceived || total != m_adListShownTotal) {
                m_adListShownAt = nowMs();
                m_adListShownTitle = title;
                m_adListShownReceived = received;
                m_adListShownTotal = total;
                poseAdBlockRow();
                redraw();
            }
        }
        return;
    }
    for (const auto& outcome : report.outcomes) {
        logLine("adblock: %s %s, HTTP %d, %llu bytes, %u rules kept, %u element hiding rules dropped, %.1f s%s%s", outcome.name.c_str(),
            outcome.result == AdListResult::Updated ? "updated" : outcome.result == AdListResult::Unchanged ? "unchanged" : adListError(outcome.result, outcome.url).c_str(),
            outcome.status, static_cast<unsigned long long>(outcome.bytes), outcome.meta.rules, outcome.dropped, outcome.seconds,
            outcome.detail.empty() ? "" : ", ", outcome.detail.c_str());
    }
    m_adListMeta = report.meta;
    // The first thing that failed, which the Settings row shows. Empty when nothing did.
    m_adListError = report.error;
    if (report.joined) {
        uint64_t size = 0;
        m_adList = checkAdList(std::string(kDataDir) + "/" + kAdBlockListName, size);
        logLine("adblock: adblock.txt put together, %llu bytes, in %.1f s", static_cast<unsigned long long>(size), report.seconds);
        if (m_adBlockOn && adBlockUsable(m_adList))
            loadAdFilter();
        else
            applyAdBlock();
    }
    if (m_state.settings.page == SettingsPage::Main) {
        poseAdBlockRow();
        redraw();
    }
}

void Session::settingsInput(const VPADStatus& status, uint32_t pressed, const Touch& touch)
{
    auto& view = m_state.settings;
    switch (touch.phase) {
    case Touch::Phase::Began:
        m_touchTarget = m_shell->hit(touch.x, touch.y);
        m_settingsCursor = SettingsItem::None;
        m_settingsDragY = touch.y;
        m_settingsDragScroll = view.scroll;
        m_scrollSounds.start(view.scroll);
        break;
    case Touch::Phase::Moved: {
        // A drag that starts in the column scrolls it.
        auto from = m_touchTarget.setting;
        if (touch.dragged && from == SettingsItem::ScrollBar) {
            // One on the bar moves the thumb with the finger instead.
            float scroll = barDragScroll(m_settingsDragScroll, touch.y - m_settingsDragY, m_shell->settingsBarTravel(), m_shell->settingsScroll());
            if (scroll != view.scroll) {
                scrollSound(view.scroll, scroll, m_shell->settingsScroll(), Sound::ScrollEnd);
                view.scroll = scroll;
                redraw();
            }
        } else if (touch.dragged && from != SettingsItem::None && from != SettingsItem::Back && from != SettingsItem::Confirm) {
            float scroll = std::clamp(m_settingsDragScroll - (touch.y - m_settingsDragY), 0.0f, m_shell->settingsScroll());
            if (scroll != view.scroll) {
                scrollSound(view.scroll, scroll, m_shell->settingsScroll(), Sound::ScrollEnd);
                view.scroll = scroll;
                redraw();
            }
        }
        break;
    }
    case Touch::Phase::Ended: {
        auto release = m_shell->hit(touch.x, touch.y);
        if (!touch.dragged && release.setting != SettingsItem::None && release.setting == m_touchTarget.setting)
            settingsActivate(release.setting);
        break;
    }
    case Touch::Phase::None:
        break;
    }
    // What the finger holds shows pressed while it stays on it, until it drags.
    SettingsItem held = SettingsItem::None;
    if (m_touching && m_touchMode == Mode::Settings) {
        // The thumb stays held while the finger drags it along the bar.
        if (m_touchTarget.setting == SettingsItem::ScrollBar)
            held = SettingsItem::ScrollBar;
        else if (!touch.dragged && m_touchTarget.setting != SettingsItem::ScrollArea && m_shell->hit(m_touchX, m_touchY).setting == m_touchTarget.setting)
            held = m_touchTarget.setting;
    }
    // The D-pad's cursor shows as a held button does, while no finger is on one.
    if (held == SettingsItem::None && m_extras.padNav)
        held = m_settingsCursor;
    if (held != view.pressed) {
        if (m_extras.stateMotion)
            logLine("state motion: settings %s %s", settingName(held != SettingsItem::None ? held : view.pressed), held != SettingsItem::None ? "held, Select" : "let go");
        view.pressed = held;
        redraw();
    }
    if (m_extras.padNav) {
        // The left stick scrolls the column the way a drag does.
        double frames = navFrames();
        double stickX;
        double stickY;
        stickPosition(status.leftStick, stickX, stickY);
        if (stickY && !m_touching) {
            float scroll = stickScrolled(view.scroll, stickY, frames, m_shell->settingsScroll());
            if (scroll != view.scroll) {
                scrollSound(view.scroll, scroll, m_shell->settingsScroll(), Sound::ScrollEnd);
                view.scroll = scroll;
                redraw();
            }
        }
        if (status.trigger & VPAD_BUTTON_DOWN)
            moveSettingsCursor(1);
        else if (status.trigger & VPAD_BUTTON_UP)
            moveSettingsCursor(-1);
        else if (status.trigger & (VPAD_BUTTON_LEFT | VPAD_BUTTON_RIGHT))
            moveSettingsAcross(status.trigger & VPAD_BUTTON_RIGHT ? 1 : -1);
        if ((pressed & VPAD_BUTTON_A) && m_settingsCursor != SettingsItem::None && m_state.settings.page != SettingsPage::None) {
            logLine("settings: A on %s", settingName(m_settingsCursor));
            settingsActivate(m_settingsCursor);
            return;
        }
    }
    if (pressed & VPAD_BUTTON_B)
        settingsActivate(SettingsItem::Back);
}

double Session::navFrames()
{
    double now = nowMs();
    double frames = m_navAt > 0 && now - m_navAt < 1000 ? (now - m_navAt) * kFramesPerMs : 1;
    m_navAt = now;
    return frames;
}

// What the D-pad can land on, in the order the page draws them: the buttons that do something now.
std::vector<SettingsItem> Session::settingsNavItems() const
{
    using Item = SettingsItem;
    const auto& view = m_state.settings;
    std::vector<Item> items;
    if (view.page == SettingsPage::Proxy) {
        items = { Item::UseProxy };
        if (view.useProxy) {
            items.insert(items.end(), { Item::ProxyServer, Item::ProxyPort, Item::UseProxyAuthentication });
            if (view.useProxyAuthentication)
                items.insert(items.end(), { Item::ProxyUser, Item::ProxyPassword });
        }
        items.push_back(Item::Confirm);
    } else if (view.page == SettingsPage::Passwords) {
        items = { Item::SaveLogins, Item::DeleteLogins, Item::Confirm };
    } else {
        // Each help button comes after its button; Passwords' help works with the row grayed.
        items = { Item::Google, Item::Yahoo, Item::HelpEngine, Item::Cookies, Item::HelpCookies };
        if (view.loginsOn)
            items.push_back(Item::Passwords);
        items.insert(items.end(), { Item::HelpPasswords, Item::Reset, Item::HelpReset, Item::Proxy, Item::HelpProxy, Item::UserAgent });
        if (view.blockAdsUsable)
            items.push_back(Item::BlockAds);
        if (view.updateListUsable)
            items.push_back(Item::UpdateAdList);
        if (view.blockTrackersUsable)
            items.push_back(Item::BlockTrackers);
        items.push_back(Item::HelpVersion);
    }
    return items;
}

// A D-pad press: the cursor goes one button on, or lands on the first one showing when it's off screen or isn't
// there, and the column scrolls to show it whole. Confirm sits in the corner, always showing.
void Session::moveSettingsCursor(int direction)
{
    auto& view = m_state.settings;
    auto items = settingsNavItems();
    float windowTop = m_shell->settingsWindowTop();
    float windowBottom = m_shell->settingsWindowBottom();
    std::vector<bool> shown;
    int cursor = -1;
    for (size_t at = 0; at < items.size(); ++at) {
        PaneRect rect;
        bool corner = items[at] == SettingsItem::Confirm;
        shown.push_back(corner || (m_shell->settingsItemRect(items[at], rect) && itemShown(static_cast<float>(rect.y), static_cast<float>(rect.height), windowTop, windowBottom)));
        if (items[at] == m_settingsCursor)
            cursor = static_cast<int>(at);
    }
    int to = cursorStep(shown, cursor, direction);
    if (to < 0 || items[to] == m_settingsCursor)
        return;
    m_settingsCursor = items[to];
    PaneRect rect;
    if (items[to] != SettingsItem::Confirm && m_shell->settingsItemRect(items[to], rect)) {
        float scroll = scrollToShow(static_cast<float>(rect.y), static_cast<float>(rect.height), windowTop, windowBottom, view.scroll, m_shell->settingsScroll());
        if (scroll != view.scroll) {
            scrollSound(view.scroll, scroll, m_shell->settingsScroll(), Sound::ScrollEnd);
            view.scroll = scroll;
        }
    }
    logLine("settings: cursor on %s", settingName(m_settingsCursor));
    redraw();
}

// Left and Right: the cursor goes to the next button on its row, a help button or the other engine, and stays put
// at the row's end.
void Session::moveSettingsAcross(int direction)
{
    auto items = settingsNavItems();
    for (size_t at = 0; at < items.size(); ++at) {
        if (items[at] != m_settingsCursor)
            continue;
        int to = static_cast<int>(at) + direction;
        if (to >= 0 && to < static_cast<int>(items.size()) && settingsRow(items[at]) && settingsRow(items[to]) == settingsRow(items[at]))
            moveSettingsCursor(direction);
        return;
    }
}

// The sound a Settings button makes as the finger lifts from it: a selection box's check, Back's cancel,
// Confirm's finish and the bar's button for the rest.
static Sound settingsSound(SettingsItem item)
{
    switch (item) {
    case SettingsItem::None:
    case SettingsItem::ScrollArea:
    case SettingsItem::ScrollBar:
        return Sound::Count;
    case SettingsItem::Google:
    case SettingsItem::Yahoo:
    case SettingsItem::UseProxy:
    case SettingsItem::UseProxyAuthentication:
    case SettingsItem::SaveLogins:
    case SettingsItem::BlockAds:
    case SettingsItem::BlockTrackers:
        return Sound::Check;
    case SettingsItem::Back:
        return Sound::Cancel;
    case SettingsItem::Confirm:
        return Sound::Finish;
    default:
        return Sound::BarButton;
    }
}

void Session::settingsActivate(SettingsItem item)
{
    auto& view = m_state.settings;
    if (m_extras.uiSoundsExtra && settingsSound(item) != Sound::Count)
        uiSound(settingsSound(item));
    view.decided = item;
    view.decidedAt = nowMs();
    if (m_extras.stateMotion)
        logLine("state motion: settings %s used, Decide", settingName(item));
    auto help = [this](const std::string& text) { askLater(text, { stockText("Dialog_Ok") }, nullptr); };
    switch (item) {
    case SettingsItem::Back:
        if (view.page == SettingsPage::Proxy || view.page == SettingsPage::Passwords)
            settingsBack();
        else {
            // A download the page started carries on in the background; only turning Block Ads off stops it.
            if (m_adLists && m_adLists->running())
                logLine("adblock: Back, the download carries on");
            view = { };
            m_settingsCursor = SettingsItem::None;
            logLine("settings: closed");
            redraw();
        }
        break;
    case SettingsItem::Confirm:
        if (view.page == SettingsPage::Passwords)
            confirmLogins();
        else
            confirmProxy();
        break;
    case SettingsItem::Google:
    case SettingsItem::Yahoo: {
        auto engine = item == SettingsItem::Google ? SearchEngine::Google : SearchEngine::Yahoo;
        std::string name = engine == SearchEngine::Google ? "Google" : "Yahoo!";
        m_settings.values().engine = engine;
        view.engine = engine;
        bool saved = m_settings.save();
        logLine("settings: search engine %s%s", name.c_str(), saved ? "" : ", settings.txt not written");
        askLater(stockText("Config_Engine_Selected", { name }), { stockText("Dialog_Ok") }, nullptr, { }, { }, true);
        redraw();
        break;
    }
    case SettingsItem::Cookies:
        askLater(stockText("Config_Confirm_CookieDelete"), { stockText("Dialog_CancelBtn"), stockText("Config_Confirm_CookieDeleteBtn") }, [this](int answer) {
            if (answer != 1)
                return;
            Biscotti::deleteCookies();
            logLine("settings: cookies deleted");
            askLater(stockText("Config_Msg_CookieDeleted"), { stockText("Dialog_Ok") }, [this](int) {
                if (!m_extras.deleteStored)
                    return;
                askLater(ownText("Own_Config_DeleteSiteData"), { ownText("Own_Dialog_NoBtn"), ownText("Own_Dialog_DeleteBtn") }, [this](int answer) {
                    if (answer != 1) {
                        logLine("settings: stored site data kept");
                        return;
                    }
                    Biscotti::deleteStoredData();
                    logLine("settings: cache and site data deleted, cookies and settings kept");
                    askLater(ownText("Own_Config_SiteDataDeleted"), { stockText("Dialog_Ok") }, nullptr);
                });
            });
        });
        break;
    case SettingsItem::Reset:
        parentalGate(m_parental.dataManage, true, [this] { resetSaveData(); });
        break;
    case SettingsItem::Proxy:
        parentalGate(m_parental.internetSetting, true, [this] {
            showSettingsPage(SettingsPage::Proxy);
            if (m_extras.systemProxy && m_console.proxy && m_consoleProxy && !m_settings.values().proxy.use)
                askLater(stockText("Config_Proxy_ValidMainSetting"), { stockText("Dialog_Ok") }, nullptr);
        });
        break;
    case SettingsItem::UserAgent:
        parentalGate(m_parental.internetSetting, false, [this] { pickUserAgent(); });
        break;
    case SettingsItem::DeveloperTools:
        break;
    case SettingsItem::HelpEngine:
        help(stockText("Config_Help_Engine"));
        break;
    case SettingsItem::HelpCookies:
        help(stockText("Config_Help_CookieDelete"));
        break;
    case SettingsItem::HelpPasswords:
        help(stockText("Config_Help_Password"));
        break;
    case SettingsItem::HelpReset:
        help(stockText("Config_Help_SaveDataInitialize"));
        break;
    case SettingsItem::HelpProxy:
        help(stockText("Config_Help_Proxy"));
        break;
    case SettingsItem::HelpVersion:
        help(stockText("Config_Help_Version"));
        break;
    case SettingsItem::UseProxy:
        view.useProxy = !view.useProxy;
        redraw();
        break;
    case SettingsItem::UseProxyAuthentication:
        if (view.useProxy) {
            view.useProxyAuthentication = !view.useProxyAuthentication;
            redraw();
        }
        break;
    case SettingsItem::ProxyServer:
        if (view.useProxy)
            showKeyboard(Keyboard::ProxyServer, view.proxyServer, stockText("Keyboard_ProxyServerGuide"));
        break;
    case SettingsItem::ProxyPort:
        if (view.useProxy)
            showKeyboard(Keyboard::ProxyPort, view.proxyPort, stockText("Keyboard_PortGuide"));
        break;
    case SettingsItem::ProxyUser:
        if (view.useProxy && view.useProxyAuthentication)
            showKeyboard(Keyboard::ProxyUser, view.proxyUser, stockText("Keyboard_UserNameGuide"));
        break;
    case SettingsItem::ProxyPassword:
        if (view.useProxy && view.useProxyAuthentication)
            showKeyboard(Keyboard::ProxyPassword, view.proxyPassword, stockText("Keyboard_PasswordGuide"), true);
        break;
    // With BISCOTTI_WEB_SAVED_LOGINS=0 it shows grayed and does nothing.
    case SettingsItem::Passwords:
        if (m_extras.savedLogins)
            showSettingsPage(SettingsPage::Passwords);
        break;
    case SettingsItem::SaveLogins:
        view.saveLogins = !view.saveLogins;
        redraw();
        break;
    // Saved at once, as a search engine pick is. Grayed with BISCOTTI_WEB_ADBLOCK set. On with no
    // list starts the download, and the filter comes on once the list is parsed.
    case SettingsItem::BlockAds: {
        if (!view.blockAdsUsable)
            break;
        bool on = !m_settings.values().blockAds;
        m_settings.values().blockAds = on;
        bool saved = m_settings.save();
        logLine("settings: Block Ads %s%s", on ? "on" : "off", saved ? "" : ", settings.txt not written");
        m_adListError.clear();
        if (on) {
            const AdListMeta* easy = findAdListMeta(m_adListMeta, kEasyList.name);
            switch (adBlockStart(adBlockUsable(m_adList), easy, static_cast<int64_t>(time(nullptr)), m_adListRefreshed)) {
            case AdBlockStart::Download:
                startAdListUpdate("Block Ads on with no list", true);
                break;
            case AdBlockStart::EnableAndRefresh:
                m_adListRefreshWaiting = true;
                break;
            case AdBlockStart::Enable:
            case AdBlockStart::EnableOwn:
                break;
            }
        }
        applyAdBlock();
        poseAdBlockRow();
        redraw();
        break;
    }
    case SettingsItem::UpdateAdList:
        if (!view.updateListUsable)
            break;
        startAdListUpdate("Update List", true);
        poseAdBlockRow();
        redraw();
        break;
    // Also Block Trackers: on downloads EasyPrivacy if it isn't there, off puts adblock.txt together
    // from EasyList alone.
    case SettingsItem::BlockTrackers: {
        if (!view.blockTrackersUsable)
            break;
        bool on = !m_settings.values().blockTrackers;
        m_settings.values().blockTrackers = on;
        bool saved = m_settings.save();
        logLine("settings: Also Block Trackers %s%s", on ? "on" : "off", saved ? "" : ", settings.txt not written");
        if (findAdListMeta(m_adListMeta, kEasyList.name))
            startAdListUpdate(on ? "Also Block Trackers on" : "Also Block Trackers off", false);
        poseAdBlockRow();
        redraw();
        break;
    }
    case SettingsItem::DeleteLogins:
        askLater(stockText("Config_Confirm_DeleteAllPassword"), { stockText("Dialog_CancelBtn"), stockText("Config_Confirm_DeleteAllPasswordBtn") }, [this](int answer) {
            if (answer != 1)
                return;
            m_deletedLogins = m_logins->records().logins.size();
            m_deletedNever = m_logins->records().never.size();
            m_logins->takeSaveFailure();
            m_logins->deleteAll();
            // The answer says what the card has, so it waits for the writer, a bounded time, with the
            // frames going on. checkLoginsDeleted has it.
            m_deleteLoginsDone = std::make_shared<std::atomic<bool>>(false);
            m_deleteLoginsAskedAt = nowMs();
            onWriter([done = m_deleteLoginsDone] { done->store(true); });
            wiiu_writer_nudge();
        });
        break;
    case SettingsItem::ScrollArea:
    case SettingsItem::ScrollBar:
    case SettingsItem::None:
        break;
    }
}

// Keeps the proxy page's edits and hands them to the engine, once they check out.
void Session::confirmProxy()
{
    const auto& view = m_state.settings;
    if (view.useProxy && trim(view.proxyServer).empty()) {
        askLater(stockText("Config_Proxy_EmptyAddress"), { stockText("Dialog_Ok") }, nullptr);
        return;
    }
    // logins.bin can't take a longer one.
    if ((view.useProxy && !(proxyServerOk(view.proxyServer) && proxyPortOk(view.proxyPort))) || view.proxyPassword.size() > kMaxLoginField) {
        askLater(stockText("Config_Proxy_InvalidChar"), { stockText("Dialog_Ok") }, nullptr);
        return;
    }
    auto& proxy = m_settings.values().proxy;
    proxy = { view.useProxy, trim(view.proxyServer), view.proxyPort, view.useProxyAuthentication, view.proxyUser, view.proxyPassword };
    bool sealed = saveProxyPassword(m_settings, *m_logins);
    applyProxy();
    logLine("settings: proxy %s%s", proxy.use ? (proxy.useAuthentication ? "on with a user" : "on") : "off",
        sealed || proxy.password.empty() ? "" : ", its password kept until Biscotti Web closes, logins.bin not written");
    showSettingsPage(SettingsPage::Main);
}

void Session::applyProxy()
{
    const auto& proxy = m_settings.values().proxy;
    auto choice = chooseProxy(proxy.use, proxy.server, proxy.port, proxy.useAuthentication,
        m_consoleProxy ? Biscotti::Net::consoleProxy() : Biscotti::Net::ConsoleProxy());
    bool user = choice.useAuthentication;
    Biscotti::setProxy(choice.host, choice.port, user ? proxy.user : std::string(), user ? proxy.password : std::string());
    auto fetches = fetchProxy(choice, proxy.user, proxy.password);
    // The players' and the engine's own fetches that name no proxy take the same route as the pages.
    Media::CurlFetcher::setAppProxy(fetches.url, fetches.console);
    m_fetchProxy->set(std::move(fetches));
    logLine("proxy: pages, media and the browser's own fetches go through %s%s", proxySourceName(choice.source),
        choice.source == ProxyChoice::Source::None ? "" : " server");
}

// Both of the console browser's questions, then everything back as it came: settings, bookmarks,
// cookies and what sites keep, and no proxy. The browser closes after.
// What the app writes about browsing outside history, bookmarks, tabs and settings: the ad block
// log, the player's per-site picks and the Mii's tip record. Reset Save Data and Clear History
// both wipe these, so a file added here goes with them.
void Session::clearBrowsingTraces()
{
    m_adBlockLog.clear();
    m_playerSites.clear();
    m_playerSitesRead = true;
    removeSaved(userData() + "/adblock-log.txt");
    removeSaved(kPlayerPath);
    removeSaved(userData() + "/tips.txt");
    logLine("history: adblock-log.txt, player.txt and tips.txt removed");
}

void Session::resetSaveData()
{
    DialogForm look = m_extras.stockDialogs ? resetForm() : DialogForm();
    askLater(resetQuestion(), { stockText("Dialog_CancelBtn"), stockText("Config_Confirm_SaveDeleteFirstBtn") }, [this, look](int answer) {
        if (answer != 1)
            return;
        askLater(stockText("Config_Confirm_SaveDeleteLast"), { stockText("Dialog_CancelBtn"), stockText("Config_Confirm_SaveDeleteLastBtn") }, [this](int answer) {
            if (answer != 1)
                return;
            m_resetWait = std::make_shared<ResetWait>();
            m_resetAskedAt = nowMs();
            // What failed before is told by the reset's answer, which comes before the browser closes.
            m_settings.takeSaveFailure();
            m_bookmarks.takeSaveFailure();
            m_logins->takeSaveFailure();
            Biscotti::deleteSiteData();
            // Closing writes no tabs back over the reset.
            m_extras.restoreTabs = false;
            removeSaved(userData() + "/tabs.txt");
            m_historyList.clear();
            removeSaved(userData() + "/history.txt");
            clearBrowsingTraces();
            m_settings.reset();
            m_settings.save();
            applyAdBlock();
            m_logins->reset();
            for (int slot = 0; slot < kBookmarkSlots; ++slot) {
                if (m_bookmarks.at(slot))
                    m_bookmarks.remove(slot);
            }
            m_bookIcons.clear();
            if (m_extras.defaultBookmarks)
                seedDefaultBookmarks(m_bookmarks);
            m_bookmarks.save();
            Biscotti::setProxy("", 0, "", "");
            // The answer waits for the writer to have run all of it, checkResetDone has it.
            onWriter([wait = m_resetWait] { wait->done.store(true); });
            wiiu_writer_nudge();
            logLine("settings: save data reset, waiting on the SD card");
        }, { }, look);
    }, { }, look);
}

// Removes a file on the SD card writer. While a reset waits, one that's there and stays counts against
// it.
void Session::removeSaved(const std::string& path)
{
    if (!m_resetWait) {
        wiiu_writer_remove(path.c_str());
        return;
    }
    onWriter([path, wait = m_resetWait] {
        if (::remove(path.c_str()) && errno != ENOENT)
            wait->failed.store(true);
    });
}

// Reset Save Data's answer, once the writer has run what it asked for or kResetWaitMs went by: what
// the card wouldn't take or let go of turns "Reset complete" into saying so. The browser closes after
// either.
void Session::checkResetDone()
{
    if (!m_resetWait)
        return;
    bool done = m_resetWait->done.load();
    if (!done && nowMs() - m_resetAskedAt < kResetWaitMs)
        return;
    bool settingsSaved = !m_settings.takeSaveFailure();
    bool bookmarksSaved = !m_bookmarks.takeSaveFailure();
    bool loginsRemoved = !m_logins->takeSaveFailure();
    bool removed = !m_resetWait->failed.load();
    m_resetWait.reset();
    bool whole = done && settingsSaved && bookmarksSaved && loginsRemoved && removed;
    logLine("settings: save data reset%s%s%s%s%s", done ? "" : ", the SD card writer didn't finish in time", settingsSaved ? "" : ", settings.txt not written",
        bookmarksSaved ? "" : ", bookmarks.txt not written", loginsRemoved ? "" : ", logins.bin not removed", removed ? "" : ", a file not removed");
    // Logins that didn't open on this console are set aside, not deleted, and the answer says so.
    m_logins->takeSetAside();
    askLater(resetAnswer(whole), { stockText("Dialog_Ok") }, [this](int) {
        logLine("close");
        SYSLaunchMenu();
    });
}

// Reads the user's logins.bin, which holds the proxy's password whether or not logins are saved, and
// moves a password an older settings.txt still has into it. A logins.bin in the shared folder goes
// to one user only, the one that took over the shared files. Only counts go in the log.
void Session::openLogins()
{
    const std::string& folder = userData();
    // A user whose slot was another account's has a folder of their own and takes over nothing.
    bool slotsFolder = folder != kDataDir && folder == userFolder(kDataDir, userSlot);
    if (slotsFolder) {
        // A save to the shared one that got cut off left logins.bin.new.
        wiiu_recover_file((std::string(kDataDir) + "/logins.bin").c_str());
        takeSharedFile(kDataDir, userSlot, "logins.bin", [](const std::string& line) { logLine("%s", line.c_str()); }, wiiu_files_fsync_here);
    }
    m_logins = std::make_unique<LoginStore>(folder, loginKeyMaterial());
    auto loaded = m_logins->load();
    auto& records = m_logins->records();
    auto& proxy = m_settings.values().proxy;
    bool sealedOnCard = loaded == LoginStore::Loaded::Opened && !records.proxyPassword.empty();
    auto start = startProxyPassword(m_settings, *m_logins);
    if (start == ProxyStart::Moved || (start == ProxyStart::NotMoved && m_logins->hasKey()))
        logLine("logins: the proxy password moved from settings.txt into logins.bin%s", start == ProxyStart::Moved ? "" : ", not written, settings.txt keeps it");
    else if (start == ProxyStart::Dropped)
        logLine("logins: settings.txt's proxy password dropped, logins.bin has a newer one");
    // The shared settings.txt this user took over keeps an older file's password until then.
    if (slotsFolder && sharedFilesOwner(kDataDir) == userSlot) {
        SettingsStore shared(kDataDir, logLine);
        if (dropSharedPassword(shared, sealedOnCard))
            logLine("logins: the shared settings.txt's proxy password dropped, this user's logins.bin has one");
    }
    const char* state = loaded == LoginStore::Loaded::Opened ? "opened"
        : loaded == LoginStore::Loaded::Missing              ? "not there"
        : loaded == LoginStore::Loaded::Unopened             ? "there but unreadable or not opening with this console's key, set aside at the next save"
                                                             : "not read, no console key, so nothing is saved";
    logLine("logins: logins.bin %s; %u saved, %u never-for-this-site sites, a proxy password %s; offering to save %s%s", state,
        static_cast<unsigned>(records.logins.size()), static_cast<unsigned>(records.never.size()), proxy.password.empty() ? "no" : "yes",
        m_extras.savedLogins && m_settings.values().saveLogins ? "on" : "off", m_extras.savedLogins ? "" : " (BISCOTTI_WEB_SAVED_LOGINS=0)");
}

// Keeps the logins page's check.
void Session::confirmLogins()
{
    auto& values = m_settings.values();
    values.saveLogins = m_state.settings.saveLogins;
    bool saved = m_settings.save();
    logLine("logins: offering to save %s%s", values.saveLogins ? "on" : "off", saved ? "" : ", settings.txt not written");
    showSettingsPage(SettingsPage::Main);
}

// Why a login form's origin gets nothing saved or filled, or null when it does: the form has to be
// over https, on a page whose certificate checked out. A certificate let through anyway could be
// anyone's page.
const char* Session::loginRefusal(const Page& page, const std::string& origin) const
{
    if (page.security == Biscotti::Security::Unverified)
        return "the certificate didn't check out";
    if (page.security == Biscotti::Security::None || !loginOriginOk(origin))
        return "not over https";
    if (!loginOriginIsPages(origin, page.address))
        return "in a frame from another site, whose certificate isn't known";
    return nullptr;
}

// A login form went: the console browser's offer to save it, or to update the password of the one
// saved for the site and user. The log never has the site, the user name or the password.
void Session::loginSubmitted(Page& page, const std::string& origin, const std::string& user, const std::string& password)
{
    if (!m_settings.values().saveLogins) {
        logPage(page, "logins: a login form went, not offered, saving is off");
        return;
    }
    if (!m_logins->hasKey()) {
        logPage(page, "logins: a login form went, not offered, no console key");
        return;
    }
    if (const char* refusal = loginRefusal(page, origin)) {
        logPage(page, "logins: a login form went, not offered, %s", refusal);
        return;
    }
    auto offer = offerFor(m_logins->records(), origin, user, password);
    switch (offer) {
    case LoginOffer::None:
        logPage(page, "logins: a login form went, already saved");
        return;
    case LoginOffer::Never:
        logPage(page, "logins: a login form went, not offered, never for this site");
        return;
    case LoginOffer::Unsaveable:
        logPage(page, "logins: a login form went, nothing to save (no password, no site or over %u bytes)", static_cast<unsigned>(kMaxLoginField));
        return;
    case LoginOffer::Save:
    case LoginOffer::Update:
        break;
    }
    bool update = offer == LoginOffer::Update;
    // The copy waiting on the answer is wiped when the question goes.
    std::shared_ptr<SavedLogin> login(new SavedLogin { origin, user, password }, [](SavedLogin* held) {
        wipe(held->password);
        delete held;
    });
    logPage(page, "logins: a login form went, asking to %s", update ? "update the password" : "save it");
    std::vector<std::string> buttons = update ? std::vector<std::string> { stockText("Dialog_Password_NotNowBtn"), stockText("Dialog_Password_UpdateBtn") } : std::vector<std::string> { stockText("Dialog_Password_NotNowBtn"), stockText("Dialog_Password_NeverForThisSiteBtn"), stockText("Dialog_Password_SaveBtn") };
    askLater(fromPage(page, update ? stockText("Dialog_Password_Update") : stockText("Dialog_Password_Save")), std::move(buttons), [this, login, update](int answer) {
        auto& records = m_logins->records();
        bool keep = answer == (update ? 1 : 2);
        if (!update && answer == 1) {
            neverFor(records, login->origin);
            bool sealed = m_logins->save();
            logLine("logins: never for this site, %u sites%s", static_cast<unsigned>(records.never.size()), sealed ? "" : ", logins.bin not written");
            return;
        }
        if (!keep) {
            logLine("logins: not now");
            return;
        }
        remember(records, login->origin, login->user, login->password);
        bool sealed = m_logins->save();
        logLine("logins: %s, %u saved%s", update ? "password updated" : "saved", static_cast<unsigned>(records.logins.size()), sealed ? "" : ", logins.bin not written");
    });
}

// A field of a login form took focus. The login saved for the site goes in when the user picked the
// field, and otherwise waits until they do.
void Session::loginFormFocused(Page& page, const std::string& origin)
{
    if (!page.loginPick.reported(&page == &current() && userFocuses())) {
        logPage(page, "logins: the page focused a login form, not filled until the field is picked");
        return;
    }
    fillSavedLogin(page, origin);
}

void Session::loginFieldPicked(Page& page)
{
    std::string origin;
    if (page.loginPick.waiting() && page.loginPick.picked(m_extras.savedLogins && page.tab->loginFieldFocused(origin)))
        fillSavedLogin(page, origin);
}

// Puts in the login saved for the site, the one used last. A keyboard already up for the field opens
// again with what went in.
void Session::fillSavedLogin(Page& page, const std::string& origin)
{
    auto& records = m_logins->records();
    if (const char* refusal = loginRefusal(page, origin)) {
        logPage(page, "logins: a login form has focus, not filled, %s", refusal);
        return;
    }
    const SavedLogin* login = loginFor(records, origin);
    if (!login) {
        logPage(page, "logins: a login form has focus, nothing saved for the site");
        return;
    }
    Biscotti::TextField held;
    bool haveField = page.tab->view().focusedTextField(held);
    if (!fillsSavedLogin(haveField, held.value)) {
        logPage(page, "logins: a login form has focus, not filled, the field has text");
        return;
    }
    page.tab->fillLogin(login->user, login->password);
    touch(records, origin);
    bool reopen = m_keyboard == Keyboard::Field && m_keyboardPage == &page && &page == &current();
    logPage(page, "logins: a login form has focus, filled the saved login%s", reopen ? ", the keyboard opened again with it" : "");
    Biscotti::TextField field;
    if (reopen && page.tab->view().focusedTextField(field))
        showFieldKeyboard(field);
}

// The console browser's warning, then the agents as a list. The choice lasts until Biscotti Web
// closes.
void Session::pickUserAgent()
{
    askLater(stockText("Config_Confirm_UserAgent"),
        { stockText("Dialog_CancelBtn"), stockText("Dialog_Ok") }, [this](int answer) {
            if (answer != 1)
                return;
            Biscotti::Popup popup;
            for (int choice = 0; choice < kUserAgentCount; ++choice)
                popup.items.push_back({ Biscotti::PopupItem::Kind::Option, userAgentName(choice) });
            popup.selected = m_userAgent;
            openList(popup);
            m_listAnswered = [this](int choice) {
                if (choice < 0 || choice >= kUserAgentCount)
                    return;
                m_userAgent = choice;
                bool local = m_extras.userAgentLocale;
                m_userAgentString = choice == kWiiUUserAgent ? stockUserAgent(m_console.region)
                                                             : agentToSend(choice, local ? m_console.language : "en", "US", local ? m_console.region : "US",
                                                                   Biscotti::defaultUserAgent());
                for (auto& page : m_pages) {
                    if (page->tab)
                        page->tab->view().setUserAgent(m_userAgentString);
                }
                m_state.settings.userAgentName = userAgentName(choice);
                logLine("settings: user agent %s, tabs send %s", userAgentName(choice).c_str(), m_userAgentString.c_str());
                askLater(stockText("Config_Msg_UserAgent"), { stockText("Dialog_Ok") }, nullptr);
            };
        }, stockText("Config_UserAgent"));
}

// Runs then when restricted is false. Restricted, it offers the PIN when pinAllowed and runs then
// once it's right, or says the function can't be used.
void Session::parentalGate(bool restricted, bool pinAllowed, std::function<void()> then)
{
    if (!restricted) {
        if (then)
            then();
        return;
    }
    logLine("settings: restricted by parental controls%s", pinAllowed && m_parental.pinRead ? ", asking for the PIN" : "");
    if (!pinAllowed || !m_parental.pinRead || !then) {
        askLater(stockText("ParentalLock_Restricted"), { stockText("Dialog_Ok") }, nullptr);
        return;
    }
    askLater(stockText("ParentalLock_ValidParentalLock"), { stockText("Dialog_CancelBtn"), stockText("ParentalLock_UnlockBtn") },
        [this, then](int answer) {
            if (answer != 1)
                return;
            m_afterPin = then;
            m_pin.arm();
            showKeyboard(Keyboard::Pin, "", stockText("Keyboard_PinCodeGuide"), true);
        });
}

// A tap at a point on the GamePad, clicking the page where it shows there.
void Session::clickPage(int x, int y)
{
    auto rect = m_screen.pageRect(false);
    if (rect.width <= 0 || rect.height <= 0)
        return;
    int pageX = (x - rect.x) * m_width / rect.width;
    int pageY = (y - rect.y) * m_height / rect.height;
    if (pageX < 0 || pageY < 0 || pageX >= m_width || pageY >= m_height)
        return;
    clickPageAt(pageX, pageY);
}

// With a page field's keyboard up, the click runs first and the keyboard goes after it, unless the
// tap was in the field: a suggestion list under the field gets its mousedown and click while the
// field still has focus.
void Session::clickPageAt(int pageX, int pageY)
{
    m_lastInput = m_lastTap = nowMs();
    Page& page = current();
    auto& view = page.tab->view();
    bool keyboardUp = m_extras.suggestRoom && m_keyboard == Keyboard::Field && m_keyboardPage == &page;
    bool focused = false;
    bool inside = false;
    tapWithKeyboard(
        m_tapFocus, keyboardUp,
        [&] {
            auto handling = std::exchange(m_userInput, UserInput::Tap);
            view.pointer(Biscotti::Pointer::Down, pageX, pageY);
            view.pointer(Biscotti::Pointer::Up, pageX, pageY);
            m_userInput = handling;
        },
        [&](bool& in) {
            Biscotti::TextField field;
            Biscotti::Rect box;
            focused = view.focusedTextField(field);
            in = inside = focused && page.tab->focusedRect(box) && pageX >= box.x && pageX < box.x + box.width && pageY >= box.y
                && pageY < box.y + box.height;
            return focused;
        },
        [&](bool blurred) {
            logLine("keyboard: tap on the page off the field, the keyboard goes after the click%s", blurred ? ", the field lost focus" : "");
            dropKeyboard(blurred ? "blur" : "tap");
        });
    // A tap on the field that already has focus changes nothing the page reports, so its keyboard
    // comes up on the next turn of the loop, unless the tap started a load. A tap elsewhere, like a
    // suggestion that keeps the field focused, leaves the keyboard down.
    if (m_extras.fieldFocus && m_keyboard == Keyboard::None && focused && inside)
        m_tapOnField = &page;
}

// A point on the GamePad in the page's pixels, held to the page's edges. False when it's off the
// page.
bool Session::pagePoint(int x, int y, int& pageX, int& pageY)
{
    auto rect = m_screen.pageRect(false);
    if (rect.width <= 0 || rect.height <= 0)
        return false;
    int rawX = (x - rect.x) * m_width / rect.width;
    int rawY = (y - rect.y) * m_height / rect.height;
    pageX = std::clamp(rawX, 0, m_width - 1);
    pageY = std::clamp(rawY, 0, m_height - 1);
    return rawX == pageX && rawY == pageY;
}

// A drag the page takes as the mouse: mousedown where the finger went down, then a move to each
// place it goes and mouseup where it lifts. The page's own handlers decide what moves, and nothing
// scrolls.
void Session::beginPageDrag(int x, int y)
{
    int pageX, pageY;
    pagePoint(x, y, pageX, pageY);
    m_pageDrag = true;
    m_pageDragMoves = 0;
    m_lastInput = nowMs();
    if (m_pageDragLines < 20) {
        ++m_pageDragLines;
        logLine("touch: drag goes to the page as the mouse, from %d,%d on the page", pageX, pageY);
    }
    auto handling = std::exchange(m_userInput, UserInput::Tap);
    current().tab->view().pointer(Biscotti::Pointer::Down, pageX, pageY);
    m_userInput = handling;
}

void Session::endPageDrag(int x, int y)
{
    if (!m_pageDrag)
        return;
    m_pageDrag = false;
    int pageX, pageY;
    pagePoint(x, y, pageX, pageY);
    auto handling = std::exchange(m_userInput, UserInput::Tap);
    current().tab->view().pointer(Biscotti::Pointer::Up, pageX, pageY);
    m_userInput = handling;
    if (m_pageDragLines < 20) {
        ++m_pageDragLines;
        logLine("touch: page drag let go at %d,%d after %d moves", pageX, pageY, m_pageDragMoves);
    }
}

// The page takes the whole GamePad under the bars, like the console browser's canvas. Between the
// bars, it fits the space under the top bar and over the toolbar, or down to the bottom with the
// toolbar slid away. The TV keeps the whole page, which it shows the same as the GamePad.
void Session::placePage(bool log)
{
    m_placedDrop = pageDrop();
    auto box = gamePadPageBox(kGamePadWidth, kGamePadHeight, kTopBarHeight, kToolbarHeight, m_state.toolbarHidden, m_betweenBars, m_placedDrop);
    int scaledWidth = static_cast<int>(box.width * m_limitedScale * m_fadeScale + 0.5f);
    int scaledHeight = static_cast<int>(box.height * m_limitedScale * m_fadeScale + 0.5f);
    m_liftPlaced = static_cast<int>(m_lift.value(nowMs()) + 0.5);
    box = liftPageBox(box, m_liftPlaced);
    m_screen.setPageRect(false, { box.x + (box.width - scaledWidth) / 2, box.y + (box.height - scaledHeight) / 2, scaledWidth, scaledHeight });
    placeTvPage();
    if (!log)
        return;
    auto fitted = fitPage(box, m_width, m_height);
    logLine("layout: the page on the GamePad at %d,%d %dx%d, %s, BISCOTTI_WEB_PAGE_BETWEEN_BARS=%s", fitted.x, fitted.y, fitted.width, fitted.height,
        !m_betweenBars ? (m_placedDrop > 0 ? "under the bars, below the top bar" : m_placedDrop < 0 ? "under the bars, lifted above the toolbar" : "under the bars") : m_state.toolbarHidden ? "under the top bar with the toolbar away" : "between the bars",
        m_betweenBars ? "0 for under them" : "1 for between them");
}

// The page on the TV scales about its middle by the same bounce and fade as the GamePad's, since
// MainTv holds the Desk too. At scale 1 it goes back to the whole screen.
void Session::placeTvPage()
{
    float scale = m_limitedScale * m_fadeScale;
    if (scale == 1) {
        if (m_tvScaled) {
            m_screen.setPageRect(true, Present::kWholeScreen);
            m_tvScaled = false;
        }
        return;
    }
    if (!m_tvScaled) {
        m_tvRest = m_screen.pageRect(true);
        if (m_tvRest.width <= 0 || m_tvRest.height <= 0)
            return;
        m_tvScaled = true;
    }
    PageBox box = scaleAbout({ m_tvRest.x, m_tvRest.y, m_tvRest.width, m_tvRest.height }, scale);
    m_screen.setPageRect(true, { box.x, box.y, box.width, box.height });
}

// Under the bars, a page starts at the top bar's bottom, the way the console browser shows it, and
// scrolls up under the bar. Past the end of its scroll it goes up by its lift, so its end shows above
// the toolbar. The start page is drawn for the whole screen and stays at the top.
int Session::pageDrop()
{
    if (m_betweenBars || m_pages.empty() || isStartPage(current().address))
        return 0;
    Page& page = current();
    if (page.bottomLift > 0)
        page.bottomLift = std::min(page.bottomLift, liftRoom());
    return static_cast<int>(std::lround((m_belowTopBar ? page.topDrop : 0) - page.bottomLift));
}

// How far the page showing can go up past the end of its scroll: what of it the toolbar covers on
// the GamePad, as it's drawn at its scale. None between the bars, with the toolbar away or on the
// start page.
double Session::liftRoom()
{
    if (m_betweenBars || m_state.toolbarHidden || m_pages.empty() || isStartPage(current().address))
        return 0;
    Page& page = current();
    Biscotti::Tab::ScrollState state;
    if (!page.tab->scrollState(state))
        return 0;
    int scaled = static_cast<int>(kGamePadHeight * m_limitedScale * m_fadeScale + 0.5f);
    int top = (m_belowTopBar ? static_cast<int>(page.topDrop + 0.5) : 0) + (kGamePadHeight - scaled) / 2;
    return bottomLiftRoom(top, top + scaled, kGamePadHeight - kToolbarHeight, state.visible.height, state.contentHeight);
}

// The page box again when the page showing has a different drop, like after a scroll or a tab switch.
void Session::followPageDrop()
{
    if (pageDrop() != m_placedDrop) {
        placePage(false);
        redraw();
    }
}

// One line with the page as the GamePad can reach it: the area down to the toolbar, the toolbar, how
// far down the page the area's top gets at the end of the scroll, the lift the page has and can
// take, and what of the page's end stays under the toolbar.
void Session::logPageExtent()
{
    if (m_pages.empty())
        return;
    Page& page = current();
    Biscotti::Tab::ScrollState state;
    if (!page.tab->scrollState(state))
        return;
    auto rect = m_screen.pageRect(false);
    Box drawn { rect.x, rect.y + static_cast<int>(std::lround(page.bottomLift)) + m_liftPlaced, rect.width, rect.height };
    int toolbar = m_state.toolbarHidden ? 0 : kToolbarHeight;
    auto extent = gamePadPageExtent(drawn, kGamePadHeight - toolbar, state.visible.height, state.contentHeight);
    double room = liftRoom();
    if (room <= 0)
        extent.maxScroll = std::max(0, state.contentHeight - state.visible.height);
    logLine("scroll: GamePad page area %dx%d, toolbar %d, max scroll %d of content %d; lift %.0f of %.0f, %d rows under the toolbar at the end",
        extent.areaWidth, extent.areaHeight, toolbar, extent.maxScroll, state.contentHeight, page.bottomLift, room,
        room > 0 ? extent.hidden : extent.hiddenUnlifted);
}

// A thread fetches each bookmarked site's /favicon.ico once a run for the bookmarks with no icon
// kept. Each icon kept is at most 64 pixels across, 16 KB on the SD and in memory.
void Session::startSiteIcons()
{
    if (!m_extras.siteIcons)
        return;
    Media::CurlFetcher::Options options;
    options.caFile = Biscotti::trustRootsFile();
    options.userAgent = Biscotti::defaultUserAgent();
    options.connectSeconds = 5;
    options.stallSeconds = 5;
    // A bigger or slower icon isn't kept: no icon for that site.
    options.maxBody = kSiteIconMaxBytes;
    options.totalSeconds = kSiteIconSeconds;
    auto curl = std::make_shared<Media::CurlFetcher>(options);
    m_siteIcons = std::make_unique<SiteIconFetcher>([curl, options, proxies = m_fetchProxy, seen = 0u, stop = m_iconsStop](const std::string& url, std::vector<uint8_t>& body) mutable {
        followProxy(*curl, options, *proxies, seen);
        auto response = curl->get(url, *stop);
        if (response.status != 200 || !response.error.empty() || response.body.empty())
            return false;
        body = std::move(response.body);
        return true;
    });
    for (int slot = 0; slot < kBookmarkSlots; ++slot) {
        const auto& bookmark = m_bookmarks.at(slot);
        if (bookmark && !m_bookIcons.count(bookmark->url) && m_siteIcons->want(bookmark->url))
            ++m_iconsPending;
    }
    logLine("icons: %d sites to fetch an icon for, %d kept, BISCOTTI_WEB_SITE_ICONS=0 for none", m_iconsPending, static_cast<int>(m_bookIcons.size()));
}

void Session::keepBookIcon(const std::string& url, const uint32_t* pixels, int width, int height)
{
    BookmarkIcon kept;
    if (!m_bookmarks.setIcon(url, pixels, width, height, &kept))
        return;
    auto icon = std::make_shared<TabIcon>();
    icon->pixels = std::move(kept.pixels);
    icon->width = kept.width;
    icon->height = kept.height;
    m_bookIcons[url] = std::move(icon);
    m_iconAddresses.erase(url);
}

void Session::startMii3D(const MiiRead& read, const Image& face)
{
    const char* on = getenv("BISCOTTI_WEB_MII3D");
    if (!on || strcmp(on, "1")) {
        logLine("mii3d: off, BISCOTTI_WEB_MII3D=1 for the 3D Mii, the 2D Mii stays");
        return;
    }
    if (read.female < 0 || !face.width) {
        logLine("mii3d: the account gave no body or no face picture, the 2D Mii stays");
        return;
    }
    MiiFigureFit fit;
    const char* fitText = getenv("BISCOTTI_WEB_MII3D_FIT");
    if (fitText && !parseMiiFigureFit(fitText, fit))
        logLine("mii3d: BISCOTTI_WEB_MII3D_FIT isn't scale,face,anchor[,drop], the defaults instead");
    m_mii3d = std::make_unique<Mii3D>(m_screen, face, read.female ? MiiBodyFiles::Body::Female : MiiBodyFiles::Body::Male,
        miiFavoriteColor(read.favoriteColor), fit);
    m_mii3d->start();
    logLine("mii3d: reading the browser's files, fit %.2f,%.2f,%.2f,%.2f, the 2D Mii until it draws", fit.scale,
        fit.faceSide, fit.anchorY, fit.faceDrop);
}

void Session::runMii3D()
{
    if (!m_mii3d)
        return;
    Mii3D::State state = m_mii3d->poll();
    if (state == Mii3D::State::Drawing && m_miiFigure < 0) {
        m_miiFigure = m_layer->addScreenTexture(m_mii3d->texture());
        const MiiFigureView& view = m_mii3d->view();
        MiiFigureQuad quad { m_miiFigure, static_cast<float>(view.shownWidth()), static_cast<float>(view.shownHeight()),
            static_cast<float>(view.anchorX), static_cast<float>(view.anchorY) };
        Mii3D* figure = m_mii3d.get();
        m_shell->setMiiFigure(quad, [figure](bool on) { figure->shown(on, nowMs()); });
        logLine("mii3d: on the toolbar and in the book in place of the 2D Mii");
        redraw();
    } else if (state == Mii3D::State::Off) {
        if (m_miiFigure >= 0) {
            m_shell->setMiiFigure({ }, nullptr);
            m_miiFigure = -1;
            logLine("mii3d: off, the 2D Mii is back");
            redraw();
        }
        m_mii3d.reset();
    }
}

void Session::runSiteIcons()
{
    if (!m_siteIcons || !m_iconsPending)
        return;
    auto results = m_siteIcons->done();
    if (results.empty())
        return;
    for (auto& result : results) {
        --m_iconsPending;
        std::string site = siteOf(result.pageUrl);
        if (!result.ok) {
            logLine("icons: none from %s", forLog(site).c_str());
            continue;
        }
        ++m_iconsFetched;
        // Every bookmark on the site with no icon of its own gets this one.
        for (int slot = 0; slot < kBookmarkSlots; ++slot) {
            const auto& bookmark = m_bookmarks.at(slot);
            if (bookmark && !m_bookIcons.count(bookmark->url) && siteOf(bookmark->url) == site)
                keepBookIcon(bookmark->url, result.icon.pixels.data(), result.icon.width, result.icon.height);
        }
        logLine("icons: %dx%d from %s, %u bytes", result.icon.width, result.icon.height, forLog(site).c_str(), static_cast<unsigned>(result.bytes));
    }
    fillBook();
    redraw();
    // The start page showing gets its icons once the last one is in.
    if (!m_iconsPending) {
        logLine("icons: done, %d fetched, %d kept, heap %.1f MiB", m_iconsFetched, static_cast<int>(m_bookIcons.size()), heapInUse());
        if (m_iconsFetched && !m_pages.empty() && isStartPage(current().address) && !current().loading) {
            if (m_extras.iconReloadWait) {
                m_startReloadPending = true;
                logLine("icons: reload waits for no touch for 2 s and nothing up");
            } else
                load(current(), startPage());
        }
    }
}

// The reload for new icons, once nothing is under a finger or on screen to lose.
void Session::runStartReload()
{
    if (!m_startReloadPending)
        return;
    if (m_pages.empty() || !isStartPage(current().address)) {
        m_startReloadPending = false;
        logLine("icons: reload dropped, the start page isn't showing");
        return;
    }
    bool somethingUp = m_keyboard != Keyboard::None || !m_state.list.empty() || (m_holdMenu && m_holdMenu->model().isOpen())
        || (m_viewer && m_viewer->isOpen()) || m_player->isOpen() || current().loading;
    if (!startReloadReady(nowMs(), m_lastTouchAt, m_touching, somethingUp))
        return;
    m_startReloadPending = false;
    logLine("icons: reloading the start page");
    load(current(), startPage());
}

// A bookmark's icon as a PNG data: address, or the globe when it has none.
std::string Session::iconAddress(const std::string& url)
{
    auto kept = m_bookIcons.find(url);
    if (!m_extras.siteIcons || kept == m_bookIcons.end() || !kept->second)
        return m_genericIcon;
    auto made = m_iconAddresses.find(url);
    if (made != m_iconAddresses.end())
        return made->second;
    SiteIcon icon { kept->second->pixels, kept->second->width, kept->second->height };
    std::vector<uint8_t> png;
    std::string address = encodePng(icon, png) ? "data:image/png;base64," + base64(std::string(png.begin(), png.end())) : m_genericIcon;
    m_iconAddresses[url] = address;
    return address;
}

// The TV's touch mark draws every loop while it shows, for its pulse, and once more to take it away.
void Session::runTouchMark()
{
    if (!m_touchMark)
        return;
    bool shown = m_touchMark->visible(nowMs());
    if (!shown && !m_touchMarkShown)
        return;
    if (shown && !m_touchMarkShown && m_touchMarkLines < 20) {
        ++m_touchMarkLines;
        logLine("touch: mark on the TV while the drag scrolls");
    }
    m_touchMarkShown = shown;
    ++m_state.pageOverlay;
    redraw();
}

// The loupe's marks follow tilt scrolling. Fades and the hint draw every loop, the frame's slow pulse
// ten times a second, and once more to take them away.
void Session::runLoupe()
{
    if (!m_loupe)
        return;
    double now = nowMs();
    bool on = m_tilt.on();
    bool wasOn = m_loupe->on();
    m_loupe->update(on, now);
    if (on != wasOn)
        logLine("loupe: %s", on ? "frame and rails in, the tipping GamePad on the TV for 3 s" : "frame and rails out");
    bool shown = m_loupe->visible(now);
    if (!shown && !m_loupeShown)
        return;
    m_loupeShown = shown;
    if (shown && !m_loupe->fading(now) && now - m_loupeDrawnAt < 100)
        return;
    m_loupeDrawnAt = now;
    ++m_state.pageOverlay;
    redraw();
}

// The Mii's balloon. The start's tip is picked once, from tips.txt in the user's folder, and goes up
// 2 s after the toolbar and the page first show together. It comes down when they don't, and
// LongPlay comes after two hours. In and Out draw every frame, Wait ten times a second.
void Session::runTips()
{
    if (!m_tips)
        return;
    double now = nowMs();
    if (!m_tipsPicked) {
        m_tipsPicked = true;
        m_tipsSince = now;
        std::string path = userData() + "/tips.txt";
        wiiu_recover_file(path.c_str());
        std::string text;
        char buffer[128];
        ssize_t got = Present::readFileUpTo(path, buffer, sizeof buffer);
        if (got > 0)
            text.assign(buffer, static_cast<size_t>(got));
        TipsRecord record = parseTipsRecord(text);
        time_t utc = time(nullptr);
        time_t local = utc + static_cast<time_t>(wiiu_clock_zone_minutes()) * 60;
        struct tm parts {};
        gmtime_r(&local, &parts);
        TipsAllowed allowed;
        allowed.tiltScroll = m_extras.tiltScroll && m_stockInput;
        allowed.curtainShow = m_extras.curtainShow;
        allowed.holdB = m_extras.holdB;
        allowed.manual = m_extras.manual;
        allowed.textSelect = m_extras.textSelect;
        m_tipWaiting = pickStartTip(record, parts.tm_mon + 1, parts.tm_mday, parts.tm_hour, static_cast<int64_t>(utc), allowed);
        std::string saved = formatTipsRecord(record);
        wiiu_writer_save(path.c_str(), saved.data(), saved.size());
        logLine("tips: start %d, %s", record.starts, m_tipWaiting ? m_tipWaiting->label : "nothing to say");
    }
    if (!m_longPlayDone && now - m_tipsSince >= kLongPlayMs) {
        m_longPlayDone = true;
        m_tipWaiting = &kTipLongPlay;
    }
    bool room = mode() == Mode::Page && m_keyboard == Keyboard::None && !m_player->isOpen() && !(m_viewer && m_viewer->isOpen()) && !m_state.toolbarHidden;
    if (!room) {
        m_tipsReadyAt = 0;
        if (m_tips->dismiss(now))
            logLine("tips: balloon down, the toolbar or the page went");
    } else if (m_tipWaiting) {
        if (m_tipsReadyAt == 0)
            m_tipsReadyAt = now + 2000;
        else if (now >= m_tipsReadyAt) {
            m_tips->show(*m_tipWaiting, now);
            logLine("tips: %s up for %.0f s", m_tipWaiting->label, MiiTipsPane::kHoldMs / 1000);
            m_tipWaiting = nullptr;
        }
    }
    bool shown = m_tips->visible(now);
    if (!shown && !m_tipsShown)
        return;
    m_tipsShown = shown;
    if (shown && !m_tips->fading(now) && now - m_tipsDrawnAt < 100)
        return;
    m_tipsDrawnAt = now;
    ++m_state.pageOverlay;
    redraw();
}

// A touch that lands on the balloon takes it down and is the balloon's until it lifts.
bool Session::tipTouch(const Touch& touch)
{
    if (!m_tips)
        return false;
    if (touch.phase == Touch::Phase::Began && m_tips->tap(touch.x, touch.y, nowMs())) {
        m_touchOnTip = true;
        logLine("tips: balloon down, tapped");
    }
    if (!m_touchOnTip)
        return false;
    if (touch.phase == Touch::Phase::Ended)
        m_touchOnTip = false;
    return true;
}

// A ripple draws every loop while it plays, and once more to take it away.
void Session::runRipples()
{
    if (m_controlRipples) {
        bool small = m_controlRipples->visible(nowMs());
        if (small || m_controlRipplesShown) {
            m_controlRipplesShown = small;
            ++m_state.pageOverlay;
            redraw();
        }
    }
    if (!m_ripples)
        return;
    bool shown = m_ripples->visible(nowMs());
    if (!shown && !m_ripplesShown)
        return;
    if (shown && !m_ripplesShown && m_rippleLines < 20) {
        ++m_rippleLines;
        logLine("touch: ripple on both screens for a tap on the page");
    }
    m_ripplesShown = shown;
    ++m_state.pageOverlay;
    redraw();
}

// The loading screen draws every loop while it's up and fading, and once more to take it away.
void Session::runLoadScreen()
{
    if (!m_loadScreen)
        return;
    double now = nowMs();
    bool shown = m_loadScreen->visible(now);
    if (!shown && !m_loadScreenShown)
        return;
    if (shown && !m_loadScreenShown)
        logLine("loading screen: up on the TV, with the empty progress bar at its top, until the first page loads");
    else if (!shown)
        logLine("loading screen: gone after %.0f ms", m_loadScreen->shownFor(now));
    m_loadScreenShown = shown;
    ++m_state.pageOverlay;
    redraw();
}

// What a page hears of amiibo, from the reader polled ten times a second. The events go to the
// page showing.
void Session::runAmiibo()
{
    if (!m_extras.amiibo)
        return;
    double now = nowMs();
    if (!m_amiibo.up() && m_amiiboPolledAt < -1e8) {
        m_amiiboPolledAt = now;
        logLine("amiibo: starting the NFC reader, read only");
        amiiboRun(m_amiibo.begin());
        bool ok = m_nfc.initialize();
        logLine("amiibo: the reader %s", ok ? "is up and searching" : "didn't start");
        amiiboRun(m_amiibo.initialized(ok));
        return;
    }
    if (!m_amiibo.up() || now - m_amiiboPolledAt < 100)
        return;
    m_amiiboPolledAt = now;
    amiiboRun(m_amiibo.poll(m_nfc.state()));
}

void Session::amiiboRun(const AmiiboWatcher::Step& step)
{
    for (auto call : step.calls) {
        switch (call) {
        case AmiiboWatcher::Call::StartDetection:
            if (!m_nfc.startDetection())
                logLine("amiibo: StartDetection failed");
            break;
        case AmiiboWatcher::Call::MountAndRead: {
            m_amiiboInfo.clear();
            bool ok = m_nfc.mountAndRead(m_amiiboInfo);
            logLine("amiibo: a tag was found, %s", ok ? "its figure ids were read" : "it couldn't be read");
            amiiboRun(m_amiibo.read(ok));
            break;
        }
        case AmiiboWatcher::Call::Unmount:
            m_nfc.unmount();
            break;
        }
    }
    for (auto& name : step.events) {
        logLine("amiibo: %s fires on the page", name.c_str());
        if (!m_pages.empty())
            current().tab->view().runJavaScript(amiiboScript(name, name == "AmiiboTagDetected" ? m_amiiboInfo : std::string()));
    }
}

// The browser's own text in the console's language, from the title's message packs. US English
// is loaded already, and a label the language's pack lacks stays US English.
void Session::loadMessages(const Look& look)
{
    std::string name = messagePackName(m_console.language, m_console.region);
    const Present::Asset* english = look.messagePack("US_English");
    const Present::Asset* local = look.messagePack(name);
    if (!m_extras.localText || name == "US_English" || !local) {
        setOwnTextPack("US_English");
        logLine("text: US English, %u texts%s", static_cast<unsigned>(Messages::active().englishSize()),
            !m_extras.localText ? ", BISCOTTI_WEB_LOCAL_TEXT=0" : name == "US_English" ? "" : (", no " + name + " pack").c_str());
        return;
    }
    std::string englishBytes(english->bytes.begin(), english->bytes.end());
    Messages::active().load(englishBytes, std::string(local->bytes.begin(), local->bytes.end()));
    setOwnTextPack(Messages::active().localSize() ? name : "US_English");
    logLine("text: the %s pack, %u texts, the rest from US English's %u", name.c_str(), static_cast<unsigned>(Messages::active().localSize()),
        static_cast<unsigned>(Messages::active().englishSize()));
}

// HOME is refused while the loading screen is up, for 5 s at most, and a press of it then shows the
// crossed-out house.
void Session::runHome()
{
    if (!m_homeNix)
        return;
    double now = nowMs();
    bool loading = m_loadScreen && HomeNixTimer::loadingRefuses(m_loadScreen->visible(now), m_loadScreen->shownFor(now));
    if (m_homeNix->refuse(loading)) {
        OSEnableHomeButtonMenu(!loading);
        logLine("home: the HOME menu is %s", loading ? "refused while the loading screen is up" : "back");
    }
    bool shown = m_homeNix->visible(now);
    if (shown || m_homeNixShown) {
        m_homeNixShown = shown;
        ++m_state.pageOverlay;
        redraw();
    }
}

// The console stays up through a video, and says when it is about to power down.
void Session::runPower()
{
    double now = nowMs();
    if (m_extras.apdVideo) {
        switch (m_apdVideo.step(ApdVideoKeeper::holds(m_videoPlaying, m_mediaPlaying), now)) {
        case ApdVideoKeeper::Step::Start:
            logLine("power: a video plays, the console's auto power-down is asked to wait (IMStartAPDVideoMode)");
            IMStartAPDVideoMode();
            break;
        case ApdVideoKeeper::Step::Again:
            IMStartAPDVideoMode();
            break;
        case ApdVideoKeeper::Step::Stop:
            logLine("power: the video stopped, the auto power-down is the system's again");
            break;
        case ApdVideoKeeper::Step::None:
            break;
        }
    }
    if (!m_apdNotice)
        return;
    if (now - m_apdPolledAt >= 1000) {
        m_apdPolledAt = now;
        uint32_t enabled = 0;
        uint32_t left = 0;
        bool known = IMIsAPDEnabled(&enabled) == 0 && IMGetTimeBeforeAPD(&left) == 0;
        if (m_apdNotice->update(known && enabled, left, now)) {
            if (m_apdNotice->visible(now))
                logLine("power: %u s before the console powers down, the notice is up on the TV", static_cast<unsigned>(left));
            else
                logLine("power: the console is no longer about to power down, the notice goes");
        }
    }
    bool shown = m_apdNotice->visible(now);
    if (shown || m_apdNoticeShown) {
        m_apdNoticeShown = shown;
        ++m_state.pageOverlay;
        redraw();
    }
}

// SE_BAR_WAITING plays again each time it ends while a load goes on past the wait.
void Session::runWaiting()
{
    if (!m_extras.waitingSound || !m_sounds || m_pages.empty())
        return;
    bool was = m_waiting.playing();
    if (m_waiting.step(current().loading, nowMs(), m_sounds->milliseconds(Sound::Waiting))) {
        sound(Sound::Waiting);
        if (!was)
            logLine("sounds: waiting sound while the page loads");
    } else if (was && !m_waiting.playing())
        logLine("sounds: waiting sound over, the load ended");
}

void Session::runIndicators()
{
    int askedX = std::exchange(m_askedX, 0);
    int askedY = std::exchange(m_askedY, 0);
    if (!m_indicators || m_pages.empty())
        return;
    double now = nowMs();
    Page& page = current();
    // Another tab, or a load starting, moves the page with no scroll from the viewer.
    if (page.id != m_indicatorPage || (page.loading && !m_indicatorLoading))
        m_indicators->restart();
    m_indicatorPage = page.id;
    m_indicatorLoading = page.loading;
    Biscotti::Tab::ScrollState state;
    ScrollAxis x;
    ScrollAxis y;
    if (page.tab->scrollState(state)) {
        x = { state.visible.x, state.visible.width, state.contentWidth };
        y = { state.visible.y, state.visible.height, state.contentHeight };
    }
    bool wasVisible = m_indicators->visible();
    if (m_indicators->update(x, y, askedX, askedY, now)) {
        ++m_state.pageOverlay;
        redraw();
    }
    if (!wasVisible && m_indicators->visible() && m_indicatorLines < 20) {
        ++m_indicatorLines;
        logLine("scroll: indicators in, view %dx%d at %d,%d of %dx%d", x.visible, y.visible, x.position, y.position, x.content, y.content);
        logPageExtent();
    }
    // While they draw, a line every 5 s with what drawing them cost.
    if (m_indicatorDraws && now - m_indicatorCostAt >= 5000) {
        if (m_indicatorCostAt > 0)
            logLine("scroll: indicators drawn %d times, %.0f us each on the CPU", m_indicatorDraws, m_indicatorTime * 1000 / m_indicatorDraws);
        m_indicatorDraws = 0;
        m_indicatorTime = 0;
        m_indicatorCostAt = now;
    }
}

// In GamePad pixels, the way the page shows there.
void Session::scrollGamePad(double x, double y)
{
    if (!m_betweenBars && !m_pages.empty() && !isStartPage(current().address) && (y > 0 || (y < 0 && current().bottomLift > 0))) {
        Page& page = current();
        Biscotti::Tab::ScrollState state;
        bool atEnd = page.tab->scrollState(state) && state.visible.y >= state.contentHeight - state.visible.height;
        double before = page.bottomLift;
        auto taken = takeBottomLift(page.bottomLift, liftRoom(), y, atEnd);
        page.bottomLift = taken.lift;
        y = taken.rest;
        if (!before && taken.lift > 0 && m_liftLines < 20) {
            ++m_liftLines;
            logPageExtent();
        }
        followPageDrop();
    }
    if (m_belowTopBar && !m_betweenBars && !m_pages.empty() && !isStartPage(current().address) && y) {
        Page& page = current();
        Biscotti::Tab::ScrollState state;
        bool atTop = !page.tab->scrollState(state) || state.visible.y <= 0;
        auto taken = takeTopDrop(page.topDrop, kTopBarHeight, y, atTop);
        page.topDrop = taken.drop;
        y = taken.rest;
        followPageDrop();
    }
    auto rect = m_screen.pageRect(false);
    if (rect.width > 0)
        scrollPage(x * m_width / rect.width, y * m_width / rect.width);
}

// The next scrollPage is a finger or a glide at x, y on the GamePad, for the wheel at the touch.
void Session::scrollAtTouch(int x, int y, Biscotti::ScrollPhase phase)
{
    auto rect = m_screen.pageRect(false);
    if (rect.width <= 0 || rect.height <= 0)
        return;
    m_scrollAt.x = std::clamp((x - rect.x) * m_width / rect.width, 0, m_width - 1);
    m_scrollAt.y = std::clamp((y - rect.y) * m_height / rect.height, 0, m_height - 1);
    m_scrollAt.phase = phase;
}

// In page pixels, positive down and right, with what's left under a whole pixel carried over. An
// axis the view has no room to go further on isn't sent to the engine, which takes a move it can't
// make as not handled. The scroll indicators still hear of it, for the bar's push against its end.
void Session::scrollPage(double x, double y)
{
    m_scrollX += x;
    m_scrollY += y;
    int dx = static_cast<int>(m_scrollX);
    int dy = static_cast<int>(m_scrollY);
    m_scrollX -= dx;
    m_scrollY -= dy;
    m_askedX += dx;
    m_askedY += dy;
    if (!dx && !dy)
        return;
    auto& tab = *current().tab;
    Biscotti::Tab::ScrollState before;
    bool known = tab.scrollState(before);
    // With the wheel at the touch, a finger or a glide goes to what's under it, which may be a box
    // that scrolls on its own, so the page's room doesn't hold it back and the engine says when
    // nothing moved.
    bool atTouch = m_gestures.wheelAtTouch && m_scrollAt.phase != Biscotti::ScrollPhase::None;
    ScrollAxis axisX { before.visible.x, before.visible.width, before.contentWidth };
    ScrollAxis axisY { before.visible.y, before.visible.height, before.contentHeight };
    if (m_edgeGuard && known && !atTouch) {
        auto room = scrollWithRoom({ static_cast<double>(dx), static_cast<double>(dy) }, axisX, axisY);
        if (dx && !room.x)
            m_scrollX = 0;
        if (dy && !room.y)
            m_scrollY = 0;
        dx = static_cast<int>(room.x);
        dy = static_cast<int>(room.y);
        if (!dx && !dy) {
            ++m_tally.skipped;
            return;
        }
    }
    if (!atTouch)
        tab.view().scroll(dx, dy);
    else if (!tab.view().scroll(dx, dy, m_scrollAt) && m_scrollAt.phase == Biscotti::ScrollPhase::Momentum) {
        // A glide stops where nothing under it can go further.
        m_flingX = m_flingY = 0;
        m_scrollX = m_scrollY = 0;
    }
    Biscotti::Tab::ScrollState after;
    if (!known || !tab.scrollState(after))
        return;
    m_tally.askedX += dx;
    m_tally.askedY += dy;
    m_tally.movedX += after.visible.x - before.visible.x;
    m_tally.movedY += after.visible.y - before.visible.y;
    for (auto outcome : { scrollOutcome(dx, before.visible.x, after.visible.x), scrollOutcome(dy, before.visible.y, after.visible.y) }) {
        if (outcome == ScrollOutcome::Stuck)
            ++m_tally.stuck;
        else if (outcome == ScrollOutcome::Opposite)
            ++m_tally.opposite;
    }
}

// A glide stops at the end of the page it runs into, and when another page shows.
void Session::stopFlingAtEnds()
{
    if (!m_flingX && !m_flingY)
        return;
    if (m_pages.empty() || m_flingPage != current().id) {
        m_flingX = m_flingY = 0;
        return;
    }
    if (!m_edgeGuard || m_gestures.wheelAtTouch)
        return;
    Page& page = current();
    Biscotti::Tab::ScrollState state;
    if (!page.tab->scrollState(state))
        return;
    auto room = scrollWithRoom({ m_flingX, m_flingY },
        { state.visible.x, state.visible.width, state.contentWidth }, { state.visible.y, state.visible.height, state.contentHeight });
    // Up at the top it still gives the page's drop back under the top bar.
    bool dropBack = m_flingY < 0 && m_belowTopBar && !m_betweenBars && !isStartPage(page.address) && page.topDrop < kTopBarHeight;
    // Down at the end it still lifts the page above the toolbar, and up it lowers it.
    bool lift = (m_flingY > 0 && page.bottomLift < liftRoom()) || (m_flingY < 0 && page.bottomLift > 0);
    m_flingX = room.x;
    if (!dropBack && !lift)
        m_flingY = room.y;
}

// One line when a drag of the page lifts: what it asked of the engine, where the view went, and how
// many moves were left out for no room, moved nothing or went the wrong way. The first ten, then
// only the ones with something to say, up to forty.
void Session::logDrag()
{
    bool odd = m_tally.skipped || m_tally.stuck || m_tally.opposite;
    if (m_tallyLines >= 40 || (m_tallyLines >= 10 && !odd))
        return;
    ++m_tallyLines;
    logLine("scroll: drag asked the engine %d,%d page px and the view went %d,%d; %d moves left out for no room, %d moved nothing, %d went the wrong way",
        m_tally.askedX, m_tally.askedY, m_tally.movedX, m_tally.movedY, m_tally.skipped, m_tally.stuck, m_tally.opposite);
}

// One line when the stick starts pushing or a drag starts moving: which way it went and which way
// that takes the view, so a console run shows the decision. The first forty of each run.
void Session::logStickStart(double x, double y, ScrollMove move)
{
    if (m_startLines >= 40)
        return;
    ++m_startLines;
    logLine("scroll: stick started at %.2f,%.2f (up positive), the view goes %s", x, y, viewHeading(move.x, move.y));
}

void Session::logDragStart(double dx, double dy, ScrollMove move)
{
    if (m_startLines >= 40)
        return;
    ++m_startLines;
    logLine("scroll: drag started, finger moved %.0f,%.0f (down positive), drag.invert %d, the view goes %s", dx, dy,
        m_dragInvert ? 1 : 0, viewHeading(move.x, move.y));
}

double Session::fitZoom() const
{
    auto rect = m_screen.pageRect(false);
    return (rect.width > 0 ? static_cast<double>(rect.width) / m_width : static_cast<double>(kGamePadWidth) / m_width) * currentPageZoom();
}

// The page zoom the page showing has, which the zoom levels are measured from.
double Session::currentPageZoom() const
{
    return m_pages.empty() ? m_pageZoom : pageZoomFor(isStartPage(m_pages[m_current]->address), m_startPageFit, m_pageZoom);
}

// A tab's page zoom follows its address: the start page lays out at 1, everything else at the
// layout zoom. A change lays the page out again at once.
void Session::followPageZoom(Page& page, const std::string& url)
{
    double zoom = pageZoomFor(isStartPage(url), m_startPageFit, m_pageZoom);
    if (zoom == page.pageZoom)
        return;
    page.pageZoom = zoom;
    page.tab->setZoom(zoom, 1);
    logPage(page, "page zoom %.3f, laid out %.0f px wide", zoom, m_width / zoom);
}

double Session::zoomOf(const Page& page) const
{
    return page.zoom > 0 ? page.zoom : std::clamp(fitZoom(), kZoomMin, kZoomMax);
}

// The fit goes in second when it's under the band between the first two levels, last but one when
// it's over the band between the last two, and otherwise takes the place of the level in the
// middle whose band it's in. Each band's ends are the harmonic means with the neighbors.
std::vector<double> Session::zoomLevels() const
{
    std::vector<double> levels(kZoomLevels, kZoomLevels + kZoomLevelCount);
    double fit = std::clamp(fitZoom(), kZoomMin, kZoomMax);
    auto between = [&](int index) { return 2 * levels[index] * levels[index + 1] / (levels[index] + levels[index + 1]); };
    int count = kZoomLevelCount;
    if (fit < between(0))
        levels.insert(levels.begin() + 1, fit);
    else if (fit > between(count - 2))
        levels.insert(levels.end() - 1, fit);
    else {
        for (int index = 1; index < count - 1; ++index) {
            if (fit <= between(index)) {
                levels[index] = fit;
                break;
            }
        }
    }
    if (!m_stockInput)
        levels.erase(levels.begin(), std::find(levels.begin(), levels.end(), fit));
    return levels;
}

// The next level in, or out, from where the zoom is or is headed.
void Session::zoomStep(Page& page, int direction)
{
    if (zoomIgnored(page, direction > 0 ? "zoom in" : "zoom out"))
        return;
    double from = zoomOf(page);
    double at = page.zoomStart > 0 ? page.zoomTo : from;
    auto levels = zoomLevels();
    double to = at;
    if (direction > 0) {
        auto next = std::upper_bound(levels.begin(), levels.end(), at * 1.001);
        if (next != levels.end())
            to = *next;
    } else {
        auto next = std::lower_bound(levels.begin(), levels.end(), at / 1.001);
        if (next != levels.begin())
            to = *(next - 1);
    }
    if (to == at) {
        sound(direction > 0 ? Sound::ZoomInLimit : Sound::ZoomOutLimit);
        if (m_extras.stateMotion) {
            m_limited = true;
            m_limitedAnim = direction > 0 ? browser_ui::Desk::Anim_ZoomInLimited : browser_ui::Desk::Anim_ZoomOutLimited;
            m_limitedAt = nowMs();
            logLine("state motion: zoom at its %s, the page bounces", direction > 0 ? "closest" : "furthest");
        }
        return;
    }
    sound(direction > 0 ? Sound::ZoomIn : Sound::ZoomOut);
    page.zoomSpeed = 0;
    page.zoomFrom = from;
    page.zoomTo = to;
    page.zoomStart = nowMs();
    logPage(page, "zoom %.2f to %.2f", from, to);
}

// The right stick's press, eased the same way as a step. The block is looked up at the fit, where
// a page pixel takes the page zoom's view pixels.
void Session::zoomByStick(Page& page)
{
    if (zoomIgnored(page, "right stick press"))
        return;
    double from = zoomOf(page);
    double at = page.zoomStart > 0 ? page.zoomTo : from;
    double fit = std::clamp(fitZoom(), kZoomMin, kZoomMax);
    Biscotti::Rect block;
    int width = page.tab->blockAt(m_width / 2, m_height / 2, block) ? block.width : 0;
    double to = stickZoomTarget(at, fit, width / currentPageZoom(), kGamePadWidth);
    logPage(page, "zoom: right stick, block %d wide, fit %.2f, %.2f to %.2f", width, fit, at, to);
    if (to == at)
        return;
    page.zoomSpeed = 0;
    page.zoomFrom = from;
    page.zoomTo = to;
    page.zoomStart = nowMs();
}

bool Session::zoomLocked(const Page& page) const
{
    return m_startPageZoom.locked(isStartPage(page.address));
}

// True, with a rate limited log line, when page is the start page and a zoom input should do nothing.
bool Session::zoomIgnored(Page& page, const char* input)
{
    if (!zoomLocked(page))
        return false;
    if (m_startPageZoom.shouldLog(nowMs()))
        logPage(page, "zoom: %s ignored on the start page", input);
    return true;
}

// Back to the fit, nothing going on.
void Session::resetZoom(Page& page)
{
    page.zoomStart = 0;
    page.zoomSpeed = 0;
    page.zoom = 0;
    page.tapZoom = { };
    page.tab->setScale(1, m_width / 2, m_height / 2);
    redraw();
}

// Magnifies around the middle of the view.
void Session::setZoom(Page& page, double zoom)
{
    page.zoom = zoom;
    page.tab->setScale(zoom / fitZoom(), m_width / 2, m_height / 2);
    redraw();
}

void Session::load(Page& page, const std::string& url)
{
    std::string address = builtinAddress(url);
    if (address != url && !address.compare(0, 5, "data:"))
        m_packedPages[address] = url;
    logPage(page, "open %s", forLog(address).c_str());
    page.tab->view().load(address);
    if (!youTubeWatchId(address).empty())
        releaseLater("a YouTube watch load");
}

// Releases run after the next Biscotti::iterate. The last reason asked wins, and BISCOTTI_WEB_RELEASE_MIB=0
// keeps the cached pages.
void Session::releaseLater(const char* why)
{
    if (m_releaseMiB)
        m_releaseFor = why;
}

// The video of a YouTube watch page alone on its embed page, in the same tab so Back returns to the
// watch page.
void Session::openLighterYouTube(Page& page, const std::string& embed)
{
    logPage(page, "the video alone on the lighter YouTube page, Back returns to the watch page");
    load(page, embed);
    releaseLater("the lighter YouTube page");
}

std::string Session::shownAddress(const std::string& address) const
{
    if (isStartPage(address))
        return { };
    for (auto& [data, name] : m_packedPages) {
        if (isPackedPage(address, data))
            return name;
    }
    return cutAddress(address, kAddressLength);
}

std::string Session::builtinAddress(const std::string& url)
{
    if (url == kAboutBookmarkURL)
        return "data:text/html;charset=utf-8;base64," + base64(aboutPage);
    if (url == kManualURL)
        return "data:text/html;charset=utf-8;base64," + base64(manualPage);
    if (url != kImageShareBookmarkURL)
        return url;
    // BISCOTTI_WEB_IMAGE_SHARE_URL goes over imageshare.url in settings.txt.
    ImageShareTarget target = imageShareTarget(m_settingsScreen ? m_settings.values().imageShareUrl : std::string(), getenv("BISCOTTI_WEB_IMAGE_SHARE_URL"));
    if (!target.rejected.empty())
        logLine("imageshare: the address isn't used, %s; imageshare.url in settings.txt or BISCOTTI_WEB_IMAGE_SHARE_URL", target.rejected.c_str());
    if (!target.url.empty())
        return target.url;
    logLine("imageshare: no address set, showing the offline page");
    return "data:text/html;charset=utf-8;base64," + base64(imageSharePage);
}

void Session::paint()
{
    m_screen.lockPage();
    m_changed.clear();
    auto& view = m_viewer && m_viewer->isOpen() ? m_viewer->view() : current().tab->view();
    view.paint([&](const uint32_t*, int, int x, int y, int width, int height) {
        m_changed.push_back({ x, y, width, height });
    });
    // The box of the <video> with the screen, when it's on this page, black until its first picture.
    Present::Rect box;
    bool boxShown = view.videoRect(box.x, box.y, box.width, box.height);
    // The controls laid out from what this paint drew, handed over with it. Image Preview has none.
    // Only their quads are made under the page lock. The commands they and the player ask of the
    // page go after it, so the present thread isn't held while they run.
    VideoWork work;
    bool controls = m_videoControlsOn && m_controlsWithPage && !m_state.viewer;
    if (controls)
        collectVideoControls(work);
    else if (m_controlsWithPage)
        m_mediaPlaying = false;
    m_screen.unlockPage(m_changed, boxShown ? &box : nullptr, 0);
    if (controls)
        answerVideoControls(work);
}

// The inline controls over the showing tab's videos: their state from the engine, what they asked
// of the elements, and the browser's dialog for one that failed.
void Session::runVideoControls()
{
    VideoWork work;
    collectVideoControls(work);
    answerVideoControls(work);
}

// The elements as the engine has them, the controls updated from them and, with the page, their quads
// handed to the screen. The page lock is held for this when the page is, so nothing in it runs the
// player or sends a command.
void Session::collectVideoControls(VideoWork& work)
{
    Page& page = current();
    auto& tab = *page.tab;
    work.elements = tab.mediaElements();
    m_mediaPlaying = false;
    for (auto& element : work.elements)
        m_mediaPlaying = m_mediaPlaying || (!element.paused && !element.ended);
    work.changed = m_videoControls->update(work.elements, tab.scale(), nowMs() / 1000);
    work.changed = std::exchange(m_videoControlsStale, false) || work.changed;
    // The box of the <video> with the screen, for the Screen's sync trace.
    for (auto& element : work.elements) {
        if (element.screen && element.box.width > 0 && element.box.height > 0) {
            work.screenBox = { element.box.x, element.box.y, element.box.width, element.box.height };
            work.anchored = true;
        }
    }
    if (m_controlsWithPage && work.changed) {
        std::vector<Quad> quads;
        m_videoControls->emit(quads, { 0, 0, m_width, m_height }, m_width, m_height);
        m_screen.setPageQuads(m_layer->pageQuads(quads), work.anchored ? &work.screenBox : nullptr);
    }
}

// What the controls and the player ask of the page, from the elements collectVideoControls made.
void Session::answerVideoControls(VideoWork& work)
{
    Page& page = current();
    auto& tab = *page.tab;
    auto& elements = work.elements;
    bool changed = work.changed;
    bool playerWas = m_player->isOpen();
    int code = m_videoControls->send(tab, [this, &page](const Biscotti::MediaElement& element, int track) {
        if (m_extras.playerMenu)
            keepCaptionsPick(hostOf(page.address), element, track);
    });
    if (code) {
        askLater(errorCodeText(code) + "\n\n" + stockText("ErrorMessage_Mp_FailedPlayingAndRetry"), { stockText("Dialog_CancelBtn"), stockText("Dialog_RetryBtn") }, [this, id = page.id](int answer) {
            Page* failed = pageById(id);
            if (answer != 1 || !failed)
                return;
            logPage(*failed, "reload after a video failed");
            failed->tab->reload();
        });
    }
    const Present::Rect* anchor = work.anchored ? &work.screenBox : nullptr;
    if (!page.playReleased) {
        for (auto& element : elements) {
            if (element.video && !element.paused && !element.ended) {
                page.playReleased = true;
                releaseLater("a video's first play since its page loaded");
                break;
            }
        }
    }
    applySitePicks(page, elements);
    if (auto ask = m_videoControls->takeMenuRequest(); ask.id) {
        for (auto& element : elements) {
            if (element.id == ask.id) {
                bool captions = ask.ask == Present::MediaControls::Controls::MenuAsk::Captions;
                openPlayerMenu(page, element, captions ? static_cast<int>(PlayerMenu::Row::Captions) : -1, Biscotti::MediaInput::Touch);
            }
        }
    }
    if (m_playerOn)
        runPlayer(page, elements);
    else {
        // Only the player reads the play starts, so with it off they'd pile up.
        m_videoControls->takePlayStarts();
        if (uint64_t id = m_videoControls->takeFullscreenRequest()) {
            const Biscotti::MediaElement* found = nullptr;
            for (auto& element : elements)
                found = element.id == id ? &element : found;
            if (!found || !leavePageFullscreen(page, *found, "its fullscreen button"))
                logLine("media: fullscreen button on element %llu, no full-screen player (WEBKIT_FULLSCREEN=0)", static_cast<unsigned long long>(id));
        }
    }
    // The quads were made before the player opened or closed, so the next frame makes them again.
    if (m_controlsWithPage) {
        if (m_player->isOpen() != playerWas)
            m_videoControlsStale = true;
        return;
    }
    // The page moving on either screen moves the controls with it.
    for (int tv = 0; tv < 2; ++tv) {
        auto rect = m_screen.pageRect(tv);
        auto& at = m_videoControlsAt[tv];
        if (rect.x != at.x || rect.y != at.y || rect.width != at.width || rect.height != at.height) {
            at = rect;
            changed = true;
        }
    }
    if (changed) {
        m_screen.setLayerBox(anchor);
        ++m_state.pageOverlay;
        redraw();
    }
}

// The full-screen player: the fullscreen button of a <video> opens it, which plays it if it's paused,
// and PlayerPolicy says when a play start or a page's fullscreen does. It goes with its element or its page,
// or when its Close is pressed, which takes the video back to the page paused.
// A video inside a fullscreen element of the page's own, with no caption tracks for the player's CC,
// stays in the page so the page's own captions and controls show over it.
bool Session::keptInPage(const Biscotti::MediaElement& element) const
{
    return PlayerPolicy::keptInPage(m_pageFullscreen, element.fullscreenAround, element.captionTracks);
}

void Session::runPlayer(Page& page, const std::vector<Biscotti::MediaElement>& elements)
{
    double now = nowMs() / 1000;
    auto find = [&](uint64_t id) -> const Biscotti::MediaElement* {
        for (auto& element : elements) {
            if (element.id == id)
                return &element;
        }
        return nullptr;
    };
    uint64_t request = m_videoControls->takeFullscreenRequest();
    auto starts = m_videoControls->takePlayStarts();
    // The video a wiiu.videoplayer call opens the player on: the one in the page's fullscreen if it
    // is playing, else the first playing one.
    const Biscotti::MediaElement* callable = nullptr;
    for (auto& element : elements) {
        if (!element.video || element.paused || element.ended)
            continue;
        if (element.fullscreen) {
            callable = &element;
            break;
        }
        if (!callable)
            callable = &element;
    }
    if (m_player->isOpen() && page.id == m_playerPage)
        callable = nullptr;
    page.videoMode.setCandidate(callable != nullptr);
    bool playerHere = m_player->isOpen() && page.id == m_playerPage;
    for (auto& call : page.videoMode.takeCalls()) {
        const char* applied = playerHere ? (call.mode >= 0 ? "applied to the open player" : "closes the player")
            : m_player->isOpen() ? "ignored, another page has the player"
            : call.mode >= 0 ? "opens the player" : "opens the player, then closes it";
        if (call.mode >= 0)
            logLine("media: the page called wiiu.videoplayer.%s(%d) on element %llu: %s", call.name, call.mode,
                static_cast<unsigned long long>(callable ? callable->id : m_player->element()),
                call.accepted ? applied : "refused, no video is playing and the player is closed");
        else
            logLine("media: the page called wiiu.videoplayer.%s() on element %llu: %s", call.name,
                static_cast<unsigned long long>(callable ? callable->id : m_player->element()),
                call.accepted ? applied : "refused, no video is playing and the player is closed");
    }
    if (m_player->isOpen() && (page.id != m_playerPage || !find(m_player->element())))
        closePlayer(page.id != m_playerPage ? "its page went" : "its element went", false);
    const Biscotti::MediaElement* opening = nullptr;
    const char* why = nullptr;
    // On a video in the page's own fullscreen the button is the way out of it.
    if (request && find(request) && leavePageFullscreen(page, *find(request), "its fullscreen button"))
        request = 0;
    if (request && request != m_player->element()) {
        opening = find(request);
        why = "its fullscreen button";
    }
    // A play start of a video with no area waits here for its metadata, which says whether it has a picture.
    for (uint64_t id : starts)
        m_pendingStarts.push_back(id);
    std::vector<uint64_t> waiting;
    for (uint64_t id : m_pendingStarts) {
        const Biscotti::MediaElement* started = find(id);
        if (!started || started->paused || started->ended || started->error || id == m_player->element())
            continue;
        PlayerPolicy::Start start;
        start.video = started->video;
        start.playsInline = started->playsInline;
        start.pageFullscreen = started->fullscreen;
        start.mediaDocument = started->mediaDocument;
        PlayerPolicy::Measure measure;
        measure.shown = started->shown;
        measure.inViewport = started->inViewport;
        measure.rendered = started->rendered;
        measure.width = started->box.width;
        measure.height = started->box.height;
        start.area = m_playerPolicy.areaOf(id, measure);
        start.settled = started->settled;
        start.readyState = started->readyState;
        start.hasVideo = started->hasVideo;
        auto choice = keptInPage(*started) ? PlayerPolicy::Choice::Stay : m_playerPolicy.choose(start);
        if (choice == PlayerPolicy::Choice::Wait) {
            waiting.push_back(id);
            continue;
        }
        if (m_playerPolicy.areaRule() && m_playerPolicy.videoInline() && !start.pageFullscreen) {
            logLine("media: element %llu area %d x %d at %d,%d (shown %s, in viewport %s, from player %s, rendered %s), %s", static_cast<unsigned long long>(id),
                started->box.width, started->box.height, started->box.x, started->box.y, started->shown ? "yes" : "no",
                started->inViewport ? "yes" : "no", m_playerPolicy.fromPlayer(id) ? "yes" : "no", started->rendered ? "yes" : "no",
                choice == PlayerPolicy::Choice::Open ? "opens the player" : start.hasVideo || !started->video ? "plays in the page" : "has no picture, plays where it is");
        }
        if (!opening && choice == PlayerPolicy::Choice::Open) {
            opening = started;
            why = started->fullscreen ? "a play start in the page's fullscreen" : start.mediaDocument ? "a media document's play start"
                : !start.area && m_playerPolicy.videoInline() ? "a play start with no area in the page" : "a play start";
        }
    }
    m_pendingStarts = std::move(waiting);
    // A page that puts a playing video into fullscreen asks for the player too.
    const Biscotti::MediaElement* inFullscreen = nullptr;
    uint64_t kept = 0;
    for (auto& element : elements) {
        if (element.video && element.fullscreen && keptInPage(element))
            kept = element.id;
        else if (element.video && element.fullscreen) {
            inFullscreen = &element;
            break;
        }
    }
    if (kept != m_keptInPage) {
        if (kept)
            logLine("media: element %llu stays in the page's own fullscreen, which draws its controls and captions over it (BISCOTTI_WEB_PAGE_FULLSCREEN=1)",
                static_cast<unsigned long long>(kept));
        else
            logLine("media: element %llu left the page's own fullscreen", static_cast<unsigned long long>(m_keptInPage));
        m_keptInPage = kept;
    }
    if (m_playerPolicy.fullscreenOpens(inFullscreen ? inFullscreen->id : 0, inFullscreen && inFullscreen->playsInline,
            inFullscreen && !inFullscreen->paused && !inFullscreen->ended, inFullscreen && !inFullscreen->fullscreenAround)
        && !opening && inFullscreen->id != m_player->element()) {
        opening = inFullscreen;
        why = "the page's fullscreen";
    }
    int calledMode = page.videoMode.viewMode();
    bool called = page.videoMode.takeOpen();
    if (called && !opening && !m_player->isOpen() && callable) {
        opening = callable;
        why = "a wiiu.videoplayer call";
        m_tvOnlyNext = calledMode == 1;
    }
    if (called && !opening) {
        logLine("media: a wiiu.videoplayer call finds no player to open, dropped");
        page.videoMode.dropUnserved();
    }
    if (opening) {
        // Another video starting takes the player over, on the screens it had.
        if (m_player->isOpen()) {
            m_tvOnlyNext = m_player->tvOnly();
            closePlayer("another video started", false);
        }
        openPlayer(page, *opening, why, now);
        if (request == opening->id && opening->paused)
            page.tab->mediaCommand(opening->id, Biscotti::MediaCommand::Play, 0, Biscotti::MediaInput::Touch);
    }
    if (!m_player->isOpen()) {
        m_videoPlaying = false;
        return;
    }

    uint64_t id = m_player->element();
    const Biscotti::MediaElement* element = find(id);
    m_videoPlaying = !element->paused && !element->ended;
    page.videoMode.update(true, m_player->tvOnly());
    auto asked = page.videoMode.take();
    if (asked.end) {
        closePlayer("the page called wiiu.videoplayer.end()", true);
        return;
    }
    if (asked.viewMode >= 0) {
        logLine("media: the page set wiiu.videoplayer.viewMode to %d", asked.viewMode);
        m_player->setTvOnly(asked.viewMode == 1, now);
    }
    m_player->setMenuUsable(m_extras.playerMenu && PlayerMenu::hasRows(*element));
    m_player->setTransport(PlayerTransport::shown(*element, elements));
    bool changed = m_player->update(*element, m_videoControls->spinner(id, now), now);
    for (auto& out : m_player->takeCommands()) {
        if (out.command == Biscotti::MediaCommand::Play && element->ended)
            logLine("media: full-screen player restarts element %llu from the end", static_cast<unsigned long long>(id));
        if (out.command == Biscotti::MediaCommand::BeginScrub)
            m_playerScrubbing = true;
        else if (out.command == Biscotti::MediaCommand::EndScrub)
            m_playerScrubbing = false;
        // A tap on the timeline goes to the page's seekto handler when it has one.
        if (out.command == Biscotti::MediaCommand::Seek && out.from == Biscotti::MediaInput::Touch && !m_playerScrubbing
            && PlayerTransport::clickSeeksBySession(*element)) {
            logLine("media: full-screen player asks the page's media session to seek element %llu to %.1f", static_cast<unsigned long long>(id), out.seconds);
            if (page.tab->mediaCommand(id, Biscotti::MediaCommand::SessionSeekTo, out.seconds, out.from))
                continue;
        }
        if (out.command == Biscotti::MediaCommand::Captions && m_extras.playerMenu)
            keepCaptionsPick(hostOf(page.address), *element, static_cast<int>(out.seconds));
        if (page.tab->mediaCommand(id, out.command, out.seconds, out.from))
            continue;
        logLine("media: full-screen player %s element %llu, gone", commandName(out.command), static_cast<unsigned long long>(id));
    }
    for (auto button : m_player->takeTransport()) {
        using PlayerTransport::Button;
        if (button == Button::Back || button == Button::Forward) {
            double target = PlayerTransport::skipTarget(*element, button == Button::Back ? -PlayerTransport::kSkip : PlayerTransport::kSkip);
            logLine("media: full-screen player skips element %llu %s, %.1f to %.1f", static_cast<unsigned long long>(id), PlayerTransport::name(button),
                element->currentTime, target);
            double by = button == Button::Back ? -PlayerTransport::kSkip : PlayerTransport::kSkip;
            if (PlayerTransport::skipsBySession(*element, by)) {
                logLine("media: full-screen player asks the page's media session to seek element %llu by %.0f s", static_cast<unsigned long long>(id), by);
                if (page.tab->mediaCommand(id, Biscotti::MediaCommand::SessionSeekBy, by, m_player->lastInput()))
                    continue;
            }
            page.tab->mediaCommand(id, Biscotti::MediaCommand::Seek, target, m_player->lastInput());
            continue;
        }
        stepPlayer(page, *element, elements, button == Button::Next ? 1 : -1);
        // A step to another element closed this player and opened that one's.
        if (m_player->element() != id)
            return;
    }
    playCues(m_player->takeCues());
    for (bool shown : m_player->takeBarMoves())
        logLine("media: full-screen player %s the bar on element %llu", shown ? "shows" : "hides", static_cast<unsigned long long>(id));
    if (m_player->takeCaptionsMenu())
        openPlayerMenu(page, *element, static_cast<int>(PlayerMenu::Row::Captions), Biscotti::MediaInput::Touch);
    for (auto action : m_player->takeActions()) {
        if (action == Present::MediaToolbar::Action::Close) {
            // A player the page's fullscreen opened takes the page out of it too, so the video is
            // back where it was in the page.
            bool around = element->fullscreen;
            closePlayer("Close", true);
            if (around)
                leavePageFullscreen(page, *element, "the player's Close");
            return;
        }
        if (action == Present::MediaToolbar::Action::Menu) {
            openPlayerMenu(page, *element, -1, m_player->lastInput());
            continue;
        }
        // The next video opens on the screens this one goes to.
        m_tvOnlyNext = m_player->tvOnly();
        if (m_extras.uiSoundsExtra)
            sound(m_player->tvOnly() ? Sound::TvOnlyOn : Sound::TvOnlyOff);
        logLine("media: full-screen player shows element %llu %s", static_cast<unsigned long long>(id),
            m_player->tvOnly() ? "on the TV alone, the page on the GamePad" : "on both screens");
        placePlayer();
    }
    if (m_player->zoom() != m_playerZoom)
        placePlayer();
    if (changed) {
        ++m_state.pageOverlay;
        redraw();
    }
}

// The page's media session handler when it has one, which plays the next item of the page's own
// list, otherwise the next element with the same data-wiiu-playlist, which the player moves to.
void Session::stepPlayer(Page& page, const Biscotti::MediaElement& element, const std::vector<Biscotti::MediaElement>& elements, int direction)
{
    const char* which = direction > 0 ? "next" : "previous";
    auto step = PlayerTransport::step(element, elements, direction);
    if (step.session) {
        logLine("media: full-screen player asks the page's media session for the %s track, element %llu", which,
            static_cast<unsigned long long>(element.id));
        auto command = direction > 0 ? Biscotti::MediaCommand::NextTrack : Biscotti::MediaCommand::PreviousTrack;
        if (!page.tab->mediaCommand(element.id, command, 0, m_player->lastInput()))
            logLine("media: the page's media session took no %s track", which);
        return;
    }
    const Biscotti::MediaElement* to = nullptr;
    for (auto& each : elements) {
        if (each.id == step.element)
            to = &each;
    }
    if (!to) {
        logLine("media: full-screen player has no %s element in %s's list", which, element.playlist.c_str());
        return;
    }
    logLine("media: full-screen player goes to the %s element in %s's list, %llu to %llu", which, element.playlist.c_str(),
        static_cast<unsigned long long>(element.id), static_cast<unsigned long long>(to->id));
    double now = nowMs() / 1000;
    m_tvOnlyNext = m_player->tvOnly();
    if (!element.paused)
        page.tab->mediaCommand(element.id, Biscotti::MediaCommand::Pause, 0, m_player->lastInput());
    closePlayer("a step along the page's list", false);
    openPlayer(page, *to, "a step along the page's list", now);
    page.tab->mediaCommand(to->id, Biscotti::MediaCommand::Play, 0, Biscotti::MediaInput::Button);
}

void Session::openPlayer(Page& page, const Biscotti::MediaElement& element, const char* why, double now)
{
    bool tvOnly = std::exchange(m_tvOnlyNext, false);
    m_playerPolicy.handedToPlayer(element.id, PlayerPolicy::hasArea(element.shown, element.box.width, element.box.height));
    m_player->open(element, tvOnly, now, !m_extras.playerMenu, m_extras.playerMenu);
    m_playerPage = page.id;
    page.videoMode.update(true, tvOnly);
    m_touchOnPlayer = false;
    logLine("media: full-screen player opens on element %llu for %s, %s, %d caption tracks, %s", static_cast<unsigned long long>(element.id), why,
        tvOnly ? "the video on the TV alone" : "the picture on both screens", element.captionTracks,
        !element.captionTracks ? "no CC" : m_extras.captions ? "CC and Y on" : "no CC, BISCOTTI_WEB_CAPTIONS=0");
    placePlayer();
}

// backToPage pauses a playing video with the pause mark over it in the page.
void Session::closePlayer(const char* why, bool backToPage)
{
    uint64_t id = m_player->element();
    Page* page = pageById(m_playerPage);
    m_playerScrubbing = false;
    // R held as the player goes: the element goes back to its own speed.
    if (m_player->fast() && page)
        page->tab->mediaCommand(id, Biscotti::MediaCommand::Rate, m_player->rateBeforeFast(), Biscotti::MediaInput::Button);
    if (page)
        page->videoMode.update(false, false);
    if (backToPage)
        m_videoControls->leftFullscreen(id, nowMs() / 1000, m_player->lastInput());
    m_player->close();
    m_touchOnPlayer = false;
    logLine("media: full-screen player closes on element %llu, %s", static_cast<unsigned long long>(id), why);
    placePlayer();
    // Last, so the page's handler finds the player gone.
    if (page)
        page->tab->videoPlayerEnded(id);
}

// The settings list, or one row's choices right away for CC's track list, in the browser's
// DropdownList. A row picked opens its choices, and a choice picked goes to the element and, for
// captions, quality and audio, is kept for the site.
void Session::openPlayerMenu(Page& page, const Biscotti::MediaElement& element, int row, Biscotti::MediaInput from, bool fromSettingsList)
{
    auto rows = PlayerMenu::rows(element);
    uint64_t pageId = page.id;
    uint64_t id = element.id;
    auto rate = element.rate;
    // The element as it is when the pick comes, which can be a while later.
    auto elementNow = [this](uint64_t pageId, uint64_t id, Page*& page) -> std::optional<Biscotti::MediaElement> {
        page = pageById(pageId);
        if (!page || !page->tab)
            return std::nullopt;
        for (auto& each : page->tab->mediaElements()) {
            if (each.id == id)
                return each;
        }
        return std::nullopt;
    };
    if (row < 0) {
        if (rows.empty())
            return;
        Biscotti::Popup popup;
        for (auto each : rows)
            popup.items.push_back({ Biscotti::PopupItem::Kind::Option, PlayerMenu::rowLabel(each, element, rate) });
        popup.selected = -1;
        logLine("media: settings open on element %llu, %d rows", static_cast<unsigned long long>(id), static_cast<int>(rows.size()));
        openList(popup);
        m_listAnswered = [this, pageId, id, rows, from, elementNow](int choice) {
            Page* now = nullptr;
            auto found = elementNow(pageId, id, now);
            if (choice < 0 || choice >= static_cast<int>(rows.size()) || !found) {
                logLine("media: settings closed on element %llu with no pick", static_cast<unsigned long long>(id));
                return;
            }
            logLine("media: settings picks %s on element %llu", PlayerMenu::name(rows[choice]), static_cast<unsigned long long>(id));
            openPlayerMenu(*now, *found, static_cast<int>(rows[choice]), from, true);
        };
        return;
    }
    auto which = static_cast<PlayerMenu::Row>(row);
    auto list = PlayerMenu::choices(which, element, rate);
    if (list.labels.empty())
        return;
    Biscotti::Popup popup;
    for (auto& label : list.labels)
        popup.items.push_back({ Biscotti::PopupItem::Kind::Option, label });
    popup.selected = list.chosen;
    logLine("media: %s list open on element %llu, %d choices, %s chosen", PlayerMenu::name(which), static_cast<unsigned long long>(id),
        static_cast<int>(list.labels.size()), list.chosen >= 0 ? list.labels[list.chosen].c_str() : "none");
    openList(popup);
    // The pick is read against the list as it showed, since tracks and variants can change while it's open.
    m_listAnswered = [this, pageId, id, which, from, fromSettingsList, elementNow, shown = element, labels = list.labels](int choice) {
        Page* now = nullptr;
        auto found = elementNow(pageId, id, now);
        std::string host = found ? hostOf(now->address) : std::string();
        bool kept = false;
        auto send = [&](const PlayerMenu::Pick& pick) {
            logLine("media: %s set to %s on element %llu", PlayerMenu::name(which), labels[choice].c_str(), static_cast<unsigned long long>(id));
            return now->tab->mediaCommand(id, pick.command, pick.value, from);
        };
        loadPlayerSites();
        switch (PlayerMenu::answer(which, shown, found ? &*found : nullptr, choice, send, m_playerSites, host, kept)) {
        case PlayerMenu::Answer::None:
            logLine("media: %s list closed on element %llu with no pick", PlayerMenu::name(which), static_cast<unsigned long long>(id));
            if (m_listBackKey && fromSettingsList && found) {
                logLine("media: B in the %s list, back to the settings list on element %llu", PlayerMenu::name(which), static_cast<unsigned long long>(id));
                openPlayerMenu(*now, *found, -1, from);
            }
            return;
        case PlayerMenu::Answer::Changed:
            logLine("media: %s list changed on element %llu before the pick, shown again", PlayerMenu::name(which), static_cast<unsigned long long>(id));
            openPlayerMenu(*now, *found, static_cast<int>(which), from, fromSettingsList);
            return;
        case PlayerMenu::Answer::Refused:
            logLine("media: element %llu refused the %s pick, kept what it had", static_cast<unsigned long long>(id), PlayerMenu::name(which));
            if (which == PlayerMenu::Row::Audio)
                askLater(ownText("Own_Player_AudioFailed"), { stockText("Dialog_Ok") }, nullptr);
            return;
        case PlayerMenu::Answer::Applied:
            break;
        }
        m_sitePicksDone[id].done |= PlayerMenu::sitePickBit(which);
        if (kept) {
            m_playerFile.save(kPlayerPath, m_playerSites.text());
            logLine("media: kept the %s pick for %s", PlayerMenu::name(which), host.c_str());
        }
    };
}

// Every Captions command, from a list, the CC button or Y, is the site's pick from then on: the
// track it shows, or off.
void Session::keepCaptionsPick(const std::string& host, const Biscotti::MediaElement& element, int track)
{
    loadPlayerSites();
    m_sitePicksDone[element.id].done |= PlayerMenu::kSitePickCaptions;
    if (!m_playerSites.keepCaptionsCommand(host, element, track))
        return;
    m_playerFile.save(kPlayerPath, m_playerSites.text());
    logLine("media: kept the captions pick for %s, %s", host.c_str(),
        PlayerMenu::captionsKey(element, track).c_str());
}

void Session::loadPlayerSites()
{
    if (m_playerSitesRead)
        return;
    m_playerSitesRead = true;
    std::string text;
    m_playerFile.read(kPlayerPath, text, SIZE_MAX);
    m_playerSites.parse(text);
}

// A site's kept caption, quality and audio picks go to each of its videos once, as soon as the
// video has a track or variant they match.
void Session::applySitePicks(Page& page, const std::vector<Biscotti::MediaElement>& elements)
{
    if (!m_extras.playerMenu)
        return;
    loadPlayerSites();
    std::string host;
    for (auto& element : elements) {
        if (!element.video)
            continue;
        auto& state = m_sitePicksDone[element.id];
        // Nothing to do once every list the element has has had its pick and took it.
        unsigned lists = (element.captionTracks ? PlayerMenu::kSitePickCaptions : 0) | (element.qualities.size() > 1 ? PlayerMenu::kSitePickQuality : 0)
            | (element.audioInfo.size() > 1 ? PlayerMenu::kSitePickAudio : 0);
        if (state.done == lists && !state.refused)
            continue;
        if (host.empty())
            host = hostOf(page.address);
        auto picks = m_playerSites.find(host);
        for (auto& pick : PlayerMenu::sitePicks(picks, element, state)) {
            int index = static_cast<int>(pick.value);
            if (pick.command == Biscotti::MediaCommand::Captions)
                logLine("media: element %llu takes %s's captions pick, %s", static_cast<unsigned long long>(element.id), host.c_str(), picks.captions.c_str());
            else if (pick.command == Biscotti::MediaCommand::SetQuality)
                logLine("media: element %llu takes %s's quality pick, %u lines, variant %d", static_cast<unsigned long long>(element.id), host.c_str(),
                    picks.quality, index);
            else
                logLine("media: element %llu takes %s's audio pick, %s, track %d", static_cast<unsigned long long>(element.id), host.c_str(),
                    picks.audio.c_str(), index);
            if (!page.tab->mediaCommand(element.id, pick.command, index, Biscotti::MediaInput::Button)) {
                PlayerMenu::sitePickRefused(state, pick.command, element);
                logLine("media: element %llu refused %s's %s pick at readyState %d, asked again past it", static_cast<unsigned long long>(element.id),
                    host.c_str(), commandName(pick.command), element.readyState);
            }
        }
    }
}

// A video in the page's own fullscreen leaves it, from its fullscreen button or the player's Close.
// False when the page has no fullscreen holding it.
bool Session::leavePageFullscreen(Page& page, const Biscotti::MediaElement& element, const char* why)
{
    Biscotti::FullscreenElement fullscreen;
    if (!element.fullscreen || !page.tab->fullscreenElement(fullscreen))
        return false;
    logLine("media: %s takes element %llu out of the page's fullscreen", why, static_cast<unsigned long long>(element.id));
    page.tab->exitFullscreen();
    return true;
}

// The picture fills the TV, and the GamePad too unless the page is there, zoomed the way the
// screen size button has it.
void Session::placePlayer()
{
    Present::Rect tv;
    Present::Rect gamePad;
    if (m_player->isOpen()) {
        tv = { 0, 0, m_width, m_height };
        if (!m_player->tvOnly())
            gamePad = { 0, 0, kGamePadWidth, kGamePadHeight };
    }
    m_playerZoom = m_player->zoom();
    m_screen.setVideoBox(true, tv, static_cast<float>(m_playerZoom));
    m_screen.setVideoBox(false, gamePad, static_cast<float>(m_playerZoom));
    ++m_state.pageOverlay;
    redraw();
}

// While the player is up the buttons go to its bar. With the picture on the GamePad every touch
// does too, and with the page there the touches off the bar and the buttons the bar doesn't use
// go to the page.
void Session::playerInput(VPADStatus& status, uint32_t pressed, const Touch& touch)
{
    double now = nowMs() / 1000;
    if (status.hold & VPAD_BUTTON_HOME) {
        m_player->cancel(now);
        m_touchOnPlayer = false;
        return;
    }
    m_player->keys(status, now);
    remotesInPlayer();
    bool bar = m_touchOnPlayer || (touch.phase == Touch::Phase::Began && m_player->takesTouch(touch.x, touch.y));
    if (bar) {
        switch (touch.phase) {
        case Touch::Phase::Began:
            m_touchOnPlayer = true;
            m_playerPart = m_player->partName(touch.x, touch.y);
            m_player->touch(touch.x, touch.y, now);
            break;
        case Touch::Phase::Moved:
            m_player->touch(touch.x, touch.y, now);
            break;
        case Touch::Phase::Ended:
            m_player->release(now);
            m_touchOnPlayer = false;
            break;
        case Touch::Phase::None:
            break;
        }
    }
    if (!m_player->tvOnly())
        return;
    // Plus is the player's settings button, where it would zoom the page.
    constexpr uint32_t kBarButtons = VPAD_BUTTON_A | VPAD_BUTTON_B | VPAD_BUTTON_X | VPAD_BUTTON_L | VPAD_BUTTON_R | VPAD_BUTTON_LEFT | VPAD_BUTTON_RIGHT
        | VPAD_BUTTON_PLUS | VPAD_BUTTON_STICK_L | VPAD_STICK_L_EMULATION_LEFT | VPAD_STICK_L_EMULATION_RIGHT | VPAD_STICK_L_EMULATION_UP
        | VPAD_STICK_L_EMULATION_DOWN;
    // Y turns the cues off and on for a video that has them, where it would open the bookmarks.
    uint32_t barButtons = kBarButtons | (m_player->takesY() ? VPAD_BUTTON_Y : 0) | (m_player->takesZl() ? VPAD_BUTTON_ZL : 0)
        | (m_player->takesZr() ? VPAD_BUTTON_ZR : 0);
    VPADStatus page = status;
    page.hold &= ~barButtons;
    page.trigger &= ~barButtons;
    page.release &= ~barButtons;
    page.leftStick = { };
    pageInput(page, pressed & ~barButtons, bar ? Touch { } : touch);
}

// A GamePad touch on the page, which the video controls take when it goes down on one of them.
// True when they have it.
bool Session::videoControlsTouch(const Touch& touch)
{
    if (!m_videoControlsOn)
        return false;
    auto rect = m_screen.pageRect(false);
    if (rect.width <= 0 || rect.height <= 0)
        return false;
    double x = double(touch.x - rect.x) * m_width / rect.width;
    double y = double(touch.y - rect.y) * m_height / rect.height;
    switch (touch.phase) {
    case Touch::Phase::Began:
        m_touchOnVideoControls = m_videoControls->press(x, y, nowMs() / 1000);
        break;
    case Touch::Phase::Moved:
        if (m_touchOnVideoControls)
            m_videoControls->drag(x, y);
        break;
    case Touch::Phase::Ended:
        if (m_touchOnVideoControls)
            m_videoControls->release(x, y);
        return std::exchange(m_touchOnVideoControls, false);
    case Touch::Phase::None:
        break;
    }
    return m_touchOnVideoControls;
}

static CertificateFacts certificateFacts(const Biscotti::Certificate& certificate)
{
    return { certificate.subject, certificate.issuer, certificate.root, certificate.notBefore, certificate.notAfter, certificate.error, certificate.errorText };
}

DialogForm Session::pageInfoDialog()
{
    auto& tab = *current().tab;
    PageSecurity security = PageSecurity::None;
    switch (tab.security()) {
    case Biscotti::Security::None:
        break;
    case Biscotti::Security::Secure:
        security = PageSecurity::Secure;
        break;
    case Biscotti::Security::InsecureContent:
        security = PageSecurity::InsecureContent;
        break;
    case Biscotti::Security::Unverified:
        security = PageSecurity::Unverified;
        break;
    }
    Biscotti::Certificate certificate;
    bool has = tab.certificate(certificate);
    CertificateFacts facts = certificateFacts(certificate);
    return pageInfoForm(m_state.address.empty() ? stockText("StartPage_Title") : cutText(tab.title(), kPageTitleBytes), m_state.address, security, has ? &facts : nullptr);
}

std::string Session::pageInfo()
{
    // Each row's heading, then what it holds.
    auto& tab = *current().tab;
    std::string text = stockText("PageInfo_PageTitle") + "\n" + (m_state.address.empty() ? stockText("StartPage_Title") : cutText(tab.title(), kPageTitleBytes));
    if (!m_state.address.empty())
        text += "\n" + stockText("PageInfo_Url") + "\n" + m_state.address;
    text += "\n" + stockText("PageInfo_Security") + "\n";
    switch (tab.security()) {
    case Biscotti::Security::None:
        text += stockText("PageInfo_Security_NonSsl");
        break;
    case Biscotti::Security::Secure:
        text += stockText("PageInfo_Security_Valid");
        break;
    case Biscotti::Security::InsecureContent:
        text += stockText("PageInfo_Security_IncludedNonSsl");
        break;
    case Biscotti::Security::Unverified:
        text += stockText("PageInfo_Security_Invalid");
        break;
    }
    Biscotti::Certificate certificate;
    if (tab.certificate(certificate))
        text += "\n" + stockText("PageInfo_CertificateOwner") + "\n" + certificate.subject + "\n" + stockText("PageInfo_CertificateIssuer") + "\n" + certificate.issuer;
    return text;
}

void Session::showKeyboard(Keyboard purpose, const std::string& text, const std::string& hint, bool password)
{
    m_keyboard = purpose;
    Present::Screen::KeyboardLook look;
    look.copyPaste = keyboardCopyPaste(m_extras.copyPaste, keyboardUse(purpose, password));
    askKeyboard(keyboardName(purpose), "none", text, hint, -1, password, look);
}

KeyboardUse Session::keyboardUse(Keyboard purpose, bool password)
{
    if (password)
        return KeyboardUse::Secret;
    switch (purpose) {
    case Keyboard::ProxyPort:
    case Keyboard::Pin:
        return KeyboardUse::Number;
    case Keyboard::BookmarkUrl:
        return KeyboardUse::Address;
    default:
        return KeyboardUse::Text;
    }
}

const char* Session::keyboardName(Keyboard purpose)
{
    switch (purpose) {
    case Keyboard::None:
        return "none";
    case Keyboard::Address:
        return "address";
    case Keyboard::Search:
        return "search";
    case Keyboard::Field:
        return "field";
    case Keyboard::User:
        return "user";
    case Keyboard::Password:
        return "password";
    case Keyboard::BookmarkTitle:
        return "bookmark-title";
    case Keyboard::BookmarkUrl:
        return "bookmark-url";
    case Keyboard::ProxyServer:
        return "proxy-server";
    case Keyboard::ProxyPort:
        return "proxy-port";
    case Keyboard::ProxyUser:
        return "proxy-user";
    case Keyboard::ProxyPassword:
        return "proxy-password";
    case Keyboard::Pin:
        return "pin";
    case Keyboard::Find:
        return "find";
    case Keyboard::Form:
        return "form-field";
    }
    return "none";
}

// What a page's field is, for the log: its tag and its type as far as the engine says.
static const char* fieldKind(const Biscotti::TextField& field)
{
    return field.multiline ? "textarea" : field.password ? "password" : "text";
}

void Session::showFieldKeyboard(const Biscotti::TextField& field)
{
    m_keyboard = Keyboard::Field;
    m_keyboardPage = &current();
    m_fieldEnterOnOk = field.enterOnOk;
    // The keyboard opens with no more than the field takes.
    std::string text = field.maxLength >= 0 ? firstCharacters(field.value, field.maxLength) : field.value;
    Present::Screen::KeyboardLook look;
    look.predict = m_extras.predict && !field.password;
    look.copyPaste = keyboardCopyPaste(m_extras.copyPaste, field.password ? KeyboardUse::Secret : KeyboardUse::Text);
    look.live = m_extras.liveTyping && !field.password;
    // The keys alone only when the field shows what's typed as it's typed.
    look.keysOnly = m_extras.keyboardOnly && look.live;
    m_keyboardKeysOnly = look.keysOnly;
    m_liftTarget = m_extras.keyboardScroll && look.keysOnly ? fieldLift(m_extras.suggestRoom && !field.multiline && !field.password) : 0;
    m_liveTyped = look.live ? text : std::string();
    m_livePushes = 0;
    // A password field's guide is the console's, not the page's placeholder.
    bool guide = m_extras.keyboardGuides && field.password;
    if (guide)
        logLine("keyboard: password field, the guide is Enter Password, not the page's placeholder");
    askKeyboard("field", fieldKind(field), text, guide ? stockText("Keyboard_PasswordGuide") : field.placeholder, field.maxLength, field.password, look);
    m_keyboardNotice = stockText("TvInfo_TextInput");
    redraw();
}

// The keyboard from the Screen, with a line saying who asked and how long everything is, never
// what's in it.
void Session::askKeyboard(const char* purpose, const char* field, const std::string& text, const std::string& hint, int maxLength,
    bool password, const Present::Screen::KeyboardLook& look)
{
    logLine("keyboard: ask %s field=%s maxlen=%d hint=%u initial=%u tv=0 copypaste=%d", purpose, field, maxLength,
        static_cast<unsigned>(characters(hint)), static_cast<unsigned>(characters(text)), look.copyPaste ? 1 : 0);
    m_screen.showKeyboard(text, hint, maxLength, password, false, look);
}

// How far the page lifts so the field with focus shows above the keys, from where it is on the
// GamePad with the page not lifted. With room, a list the page shows under the field fits too.
double Session::fieldLift(bool room)
{
    Biscotti::Rect field;
    auto rect = m_screen.pageRect(false);
    if (m_pages.empty() || m_width <= 0 || m_height <= 0 || rect.width <= 0 || rect.height <= 0 || !current().tab->focusedRect(field)) {
        logLine("keyboard: lift 0, no place for the field");
        return 0;
    }
    double scale = static_cast<double>(rect.height) / m_height;
    int top = static_cast<int>(rect.y + m_liftPlaced + field.y * scale + 0.5);
    int bottom = static_cast<int>(rect.y + m_liftPlaced + (field.y + field.height) * scale + 0.5);
    // Only the keys alone lift the page, so the strip over them is the edge.
    int edge = keyboardEdge(true);
    int margin = kKeyboardMargin + (room ? kSuggestRoom : 0);
    double lift = keyboardLift(top, bottom, edge, margin, kTopBarHeight, kGamePadHeight);
    logLine("keyboard: lift %d, the field at rows %d to %d on the GamePad, the strip from %d, the keys from %d, %d px under the field for suggestions",
        static_cast<int>(lift + 0.5), top, bottom, edge, kKeyboardTop, room ? kSuggestRoom : 0);
    return lift;
}

// The page eases up while a field's keys alone are over where it shows, and back down when they go
// or the page changes under them.
void Session::runKeyboardLift()
{
    double now = nowMs();
    bool up = m_keyboard == Keyboard::Field && m_keyboardKeysOnly && !m_pages.empty() && m_keyboardPage == &current();
    double target = up ? m_liftTarget : 0;
    if (target != m_lift.target()) {
        if (!target)
            logLine("keyboard: lift back, %d px", m_liftPlaced);
        m_lift.to(target, now);
    }
    if (static_cast<int>(m_lift.value(now) + 0.5) != m_liftPlaced) {
        placePage(false);
        redraw();
    }
}

// A keyboard for a page that's gone, or whose field is, taken down with no answer.
void Session::dropKeyboard(const char* why)
{
    m_screen.hideKeyboard(why);
    // A sign-in half typed, and the text the live field had, don't stay in memory.
    m_user.clear();
    m_liveTyped.clear();
    m_keyboard = Keyboard::None;
    m_state.addressEditing = false;
    m_keyboardPage = nullptr;
    m_keyboardNotice.clear();
    redraw();
}

bool Session::userFocuses() const
{
    return m_extras.fieldFocus ? m_userInput != UserInput::None : nowMs() - m_lastInput < kFocusFollowsInput;
}

bool Session::pageDialogShows(Page& page)
{
    if (page.dialogRun.shows(m_turns))
        return true;
    if (page.dialogRun.firstRefused())
        logPage(page, "dialog: over %d from one script, the rest don't show", kDialogsPerScript);
    return false;
}

// A page's text field took focus. Only a tap or A the page is handling brings its keyboard up, as
// on the console browser, not a page focusing a field by itself; A on it does after. Only the tab
// showing gets one, since only it gets taps and A.
void Session::fieldFocused(Page& page, const Biscotti::TextField& field)
{
    double now = nowMs();
    bool canRaise = userFocuses();
    auto move = focusMove(&page == &current(), m_keyboard == Keyboard::Field, m_keyboardPage == &page, m_keyboard != Keyboard::None, canRaise);
    bool raise = move == FocusMove::Raise;
    const char* last = m_lastInput <= 0 ? "none" : m_lastTap == m_lastInput ? "tap" : "A";
    const char* during = m_userInput == UserInput::Tap ? "inside a tap" : m_userInput == UserInput::A ? "inside A" : "by the page";
    logLine("keyboard: field focused, input %d ms ago (%s), %s type=%s maxlen=%d, %s, %s", m_lastInput > 0 ? static_cast<int>(now - m_lastInput) : -1,
        last, field.multiline ? "textarea" : "input", fieldKind(field), field.maxLength, during, raise ? "keyboard up" : "no keyboard");
    // The page moved focus with the keyboard up, so its text would land in the new field.
    if (move == FocusMove::Drop)
        dropKeyboard("focus moved");
    if (raise) {
        showFieldKeyboard(field);
        // After the keyboard, which opens again with what goes in.
        loginFieldPicked(page);
    }
}

// Text typed so far into a page field's keyboard goes into the field, so the page sees input
// events and can show its own suggestions while the keyboard is up. It only goes into a text field
// that has focus and isn't a password.
void Session::liveTyping()
{
    std::string text;
    if (!m_screen.keyboardTyped(text))
        return;
    if (m_keyboard == Keyboard::Search && m_state.search.up) {
        m_state.search.text = text;
        if (m_suggestSchedule.typed(suggestQuery(text), nowMs()) || suggestQuery(text).empty())
            m_suggestPager.clear();
        updateSearchBand();
        return;
    }
    if (m_keyboard == Keyboard::Address && m_state.addressEditing) {
        m_state.addressTyped = std::move(text);
        m_state.addressMovedAt = nowMs();
        redraw();
        return;
    }
    Biscotti::TextField focused;
    bool havePage = m_keyboardPage != nullptr;
    bool has = havePage && m_keyboardPage->tab->view().focusedTextField(focused);
    switch (liveTarget(m_keyboard == Keyboard::Field, havePage, has, has && focused.password)) {
    case LiveTarget::Skip:
        return;
    case LiveTarget::Drop:
        dropKeyboard("field gone");
        return;
    case LiveTarget::Push:
        break;
    }
    m_keyboardPage->tab->view().setTextFieldValue(text);
    m_liveTyped = std::move(text);
    if (!m_livePushes++)
        logLine("keyboard: live text goes to the field as it's typed");
}

void Session::keyboardAnswers()
{
    std::string text;
    auto answer = m_screen.keyboardAnswer(text);
    if (answer == Present::Screen::KeyboardAnswer::None)
        return;
    auto purpose = std::exchange(m_keyboard, Keyboard::None);
    m_state.addressEditing = false;
    // closeTab clears it when its tab goes, so it's there or null.
    Page* page = std::exchange(m_keyboardPage, nullptr);
    bool ok = answer == Present::Screen::KeyboardAnswer::Ok;
    if (!m_keyboardNotice.empty()) {
        m_keyboardNotice.clear();
        redraw();
    }
    switch (purpose) {
    case Keyboard::Address:
        if (ok) {
            // Only a search turns out different by engine.
            bool search = addressToURL(text, SearchEngine::Google) != addressToURL(text, SearchEngine::Yahoo);
            withEngine(search, [this, text] {
                auto url = addressToURL(text, m_settings.values().engine);
                if (!url.empty())
                    load(current(), url);
            });
        }
        break;
    case Keyboard::Search:
        if (ok && !trim(text).empty())
            withEngine(true, [this, text] { load(current(), searchURL(trim(text), m_settings.values().engine)); });
        break;
    case Keyboard::Field:
        if (m_livePushes)
            logLine("keyboard: %u live changes went to the field", m_livePushes);
        if (ok && page) {
            // A live field already has what was typed, unless the last change came with the answer.
            bool has = m_livePushes && text == m_liveTyped;
            m_pressEnter = (has || page->tab->view().setTextFieldValue(text)) && Biscotti::View::okSendsEnter(m_fieldEnterOnOk, text);
            m_pressEnterPage = page->id;
        }
        m_liveTyped.clear();
        m_livePushes = 0;
        break;
    case Keyboard::User:
        if (!page)
            break;
        if (!ok) {
            page->tab->cancelAuthentication();
            break;
        }
        m_user = text;
        showKeyboard(Keyboard::Password, "", stockText("Keyboard_PasswordGuide"), true);
        m_keyboardPage = page;
        break;
    case Keyboard::Password:
        if (page) {
            if (ok)
                page->tab->authenticate(m_user, text);
            else
                page->tab->cancelAuthentication();
        }
        m_user.clear();
        break;
    case Keyboard::Find:
        if (ok && page == &current() && !trim(text).empty())
            findBegin(trim(text));
        break;
    case Keyboard::BookmarkTitle:
        if (ok && m_state.book.editing >= 0)
            m_state.book.editTitle = text;
        redraw();
        break;
    case Keyboard::BookmarkUrl:
        if (ok && m_state.book.editing >= 0 && !trim(text).empty())
            m_state.book.editUrl = bookmarkAddress(text);
        redraw();
        break;
    case Keyboard::ProxyServer:
    case Keyboard::ProxyPort:
    case Keyboard::ProxyUser:
    case Keyboard::ProxyPassword: {
        auto& view = m_state.settings;
        if (!ok || view.page != SettingsPage::Proxy)
            break;
        (purpose == Keyboard::ProxyServer ? view.proxyServer
            : purpose == Keyboard::ProxyPort ? view.proxyPort
            : purpose == Keyboard::ProxyUser ? view.proxyUser : view.proxyPassword) = text;
        redraw();
        break;
    }
    case Keyboard::Pin: {
        auto then = std::exchange(m_afterPin, nullptr);
        if (!ok && m_launchLocked) {
            // Backing out of the PIN goes back to the question.
            launchGateAsk();
            break;
        }
        if (!ok || !then)
            break;
        switch (m_pin.attempt(parentalPinMatches(m_parental, text))) {
        case PinTries::Result::Accepted:
            logLine("settings: the PIN let it through");
            then();
            break;
        case PinTries::Result::Again:
            logLine("settings: wrong PIN, %d tries left", m_pin.left());
            askLater(stockText("ParentalLock_FailedDialog"), { stockText("Dialog_Ok") }, [this, then](int) {
                m_afterPin = then;
                showKeyboard(Keyboard::Pin, "", stockText("Keyboard_PinCodeGuide"), true);
            });
            break;
        case PinTries::Result::Locked:
            logLine("settings: wrong PIN, no tries left");
            askLater(stockText("ParentalLock_FailedAndQuitDialog"), { stockText("Dialog_Ok") }, [this](int) {
                if (m_launchLocked) {
                    logLine("close");
                    SYSLaunchMenu();
                }
            });
            break;
        }
        break;
    }
    case Keyboard::Form:
        if (ok && !m_questions.empty() && m_formEditing >= 0 && m_formEditing < static_cast<int>(m_questions.front().form.fields.size())) {
            m_questions.front().form.fields[m_formEditing].text = text;
            m_state.form = m_questions.front().form;
        }
        m_formEditing = -1;
        m_touching = false;
        m_ignoreTouchUntilUp = true;
        redraw();
        break;
    case Keyboard::None:
        break;
    }
}

int Session::ask(const std::string& text, std::vector<std::string> buttons, const std::string& title)
{
    // A keyboard up for something else goes, since nothing takes its answer while the dialog is up.
    if (m_keyboard != Keyboard::None)
        dropKeyboard("ask");
    // A question of the app's own can be up already. This one goes over it, and it comes back after.
    auto hiddenText = std::exchange(m_state.dialog, pageDialogText(text));
    auto hiddenButtons = std::exchange(m_state.dialogButtons, std::move(buttons));
    auto hiddenTitle = std::exchange(m_state.dialogTitle, title);
    // A page's alert or confirm is a titled message, which scrolls with a bar of its own when it is
    // taller than the box, as the queued titled messages do.
    DialogForm message;
    bool scrolling = m_extras.infoDialogs && !title.empty() && text.find_first_not_of(" \n") != std::string::npos;
    if (scrolling) {
        message = messageForm(pageDialogText(text));
        m_askForm = &message;
        logLine("dialog: \"%s\" up as a message that scrolls if it is taller than the box", title.c_str());
    }
    // Whatever form was up stays out of this dialog either way.
    DialogForm hiddenForm = std::exchange(m_state.form, scrolling ? message : DialogForm { });
    redraw();
    int answer = -1;
    while (answer < 0 && !m_quitting) {
        m_pulse.beat();
        VPADStatus status;
        bool padRead = readGamePad(status);
        if (!padRead)
            status = { };
        // A remote's buttons answer too, with the GamePad gone as well, as they do outside a page's question.
        readRemotes(status);
        if (inputFrame(padRead, status.hold | status.trigger | status.release, m_pad.down())) {
            uint32_t pressed = (status.hold & ~m_held) | m_remoteEdges.trigger();
            m_held = status.hold;
            if (m_screen.keyboardInput(status)) {
                m_touching = false;
                m_ignoreTouchUntilUp = true;
            } else {
                Touch touch = trackTouch(status);
                if (!formInput(pressed, touch))
                    answer = dialogInput(pressed, touch);
            }
        }
        if (m_shell->animating())
            redraw();
        OSSleepTicks(OSMillisecondsToTicks(16));
    }
    sound(answerSound(answer, static_cast<int>(m_state.dialogButtons.size())));
    m_state.dialogAnswer = answer;
    m_askForm = nullptr;
    m_state.form = std::move(hiddenForm);
    m_state.dialog = std::move(hiddenText);
    m_state.dialogButtons = std::move(hiddenButtons);
    m_state.dialogTitle = std::move(hiddenTitle);
    redraw();
    // Quitting takes the first button, Cancel where there are two.
    return answer < 0 ? 0 : answer;
}

bool Session::askText(const std::string& hint, const std::string& text, std::string& result)
{
    if (m_extras.prompt)
        return askPrompt(hint, text, result);
    // The page's question takes the keyboard from whatever had it.
    m_keyboard = Keyboard::None;
    m_keyboardPage = nullptr;
    askKeyboard("prompt", "none", text, hint, -1, false);
    m_keyboardNotice = stockText("TvInfo_TextInput");
    redraw();
    bool ok = false;
    while (!m_quitting) {
        m_pulse.beat();
        VPADStatus status;
        bool padRead = readGamePad(status);
        if (!padRead)
            status = { };
        // A remote's buttons reach the keyboard too, as they do in a page's other questions.
        readRemotes(status);
        if (inputFrame(padRead, status.hold | status.trigger | status.release, m_pad.down())) {
            m_held = status.hold;
            m_screen.keyboardInput(status);
        }
        std::string typed;
        auto answer = m_screen.keyboardAnswer(typed);
        if (answer != Present::Screen::KeyboardAnswer::None) {
            ok = answer == Present::Screen::KeyboardAnswer::Ok;
            if (ok)
                result = typed;
            break;
        }
        OSSleepTicks(OSMillisecondsToTicks(16));
    }
    if (m_quitting)
        m_screen.hideKeyboard("quit");
    m_touching = false;
    m_ignoreTouchUntilUp = true;
    m_keyboardNotice.clear();
    redraw();
    return ok;
}

// DPrompt: the question over a field with the page's default in it, Cancel and OK. A tap on the
// field, or A with the cursor on it, brings up the keyboard with what's in it, and its OK puts the
// text back in the field. The cursor starts on the field, as a form's does, and moves as it does in a
// form, Down to OK, Left and Right between the buttons, Up back. The dialog's OK answers with the field.
bool Session::askPrompt(const std::string& message, const std::string& text, std::string& result)
{
    // A keyboard up for something else goes, since nothing takes its answer while the prompt is up.
    if (m_keyboard != Keyboard::None)
        m_screen.hideKeyboard("prompt");
    m_keyboard = Keyboard::None;
    m_keyboardPage = nullptr;
    auto hiddenText = std::exchange(m_state.dialog, pageDialogText(message));
    auto hiddenButtons = std::exchange(m_state.dialogButtons, { stockText("Dialog_CancelBtn"), stockText("Dialog_Ok") });
    auto hiddenTitle = std::exchange(m_state.dialogTitle, stockText("Dialog_JavaScriptTitle"));
    auto hiddenField = std::exchange(m_state.dialogField, text);
    // A form up in the app's own question would draw over the prompt.
    auto hiddenForm = std::exchange(m_state.form, DialogForm { });
    m_state.promptCursor = 0;
    m_state.promptScroll = 0;
    m_formScroll.release();
    redraw();
    int answer = -1;
    bool typing = false;
    while (answer < 0 && !m_quitting) {
        m_pulse.beat();
        VPADStatus status;
        bool padRead = readGamePad(status);
        if (!padRead)
            status = { };
        readRemotes(status);
        bool read = inputFrame(padRead, status.hold | status.trigger | status.release, m_pad.down());
        uint32_t pressed = read ? (status.hold & ~m_held) | m_remoteEdges.trigger() : 0;
        if (read)
            m_held = status.hold;
        if (typing) {
            if (read)
                m_screen.keyboardInput(status);
            std::string typed;
            auto done = m_screen.keyboardAnswer(typed);
            if (done != Present::Screen::KeyboardAnswer::None) {
                typing = false;
                if (done == Present::Screen::KeyboardAnswer::Ok) {
                    m_state.dialogField = typed;
                    m_state.promptCursor = 2;
                }
                m_touching = false;
                m_ignoreTouchUntilUp = true;
                m_keyboardNotice.clear();
                redraw();
            }
        } else if (read && !m_screen.keyboardInput(status)) {
            Touch touch = trackTouch(status);
            bool opening = m_shell->dialogOpening(nowMs());
            // A question too tall for the box scrolls under a drag, or under Up and Down from the field.
            int most = m_shell->formMaxScroll();
            int scroll = promptStep(m_state.promptScroll, most, m_state.promptCursor, pressed & VPAD_BUTTON_UP, pressed & VPAD_BUTTON_DOWN);
            if (most > 0 && touch.phase == Touch::Phase::Began)
                m_formScroll.release();
            if (most > 0 && touch.phase == Touch::Phase::Moved && touch.dragged && m_touchTarget.target != Target::DialogButton)
                scroll = clampScroll(m_state.promptScroll + m_formScroll.drag(touch.dy), most);
            if (scroll >= 0) {
                if (scroll != m_state.promptScroll) {
                    scrollSound(m_state.promptScroll, scroll, most, Sound::ScrollMessageEnd);
                    m_state.promptScroll = scroll;
                    redraw();
                }
                pressed &= ~(VPAD_BUTTON_UP | VPAD_BUTTON_DOWN);
            }
            int moved = moveFormCursor(m_state.promptCursor, 1, 2, pressed & VPAD_BUTTON_UP, pressed & VPAD_BUTTON_DOWN, pressed & VPAD_BUTTON_LEFT,
                pressed & VPAD_BUTTON_RIGHT);
            if (!opening && moved != m_state.promptCursor) {
                m_state.promptCursor = moved;
                // Back on the field, the field shows, at the question's end.
                if (moved == 0)
                    m_state.promptScroll = most;
                noteDialogCursor(pressed, touch);
                logLine("prompt: cursor on %s", moved == 0 ? "the field" : moved == 1 ? "Cancel" : "OK");
                redraw();
            } else if (!opening && (pressed & VPAD_BUTTON_A) && m_state.promptCursor >= 1) {
                noteDialogCursor(pressed, touch);
                answer = m_state.promptCursor - 1;
            } else if (!opening && ((touch.phase == Touch::Phase::Began && m_shell->hit(touch.x, touch.y).target == Target::DialogField)
                           || ((pressed & VPAD_BUTTON_A) && m_state.promptCursor == 0))) {
                if (pressed & VPAD_BUTTON_A)
                    logLine("prompt: A on the field, keyboard up");
                askKeyboard("prompt-field", "none", *m_state.dialogField, "", 255, false);
                typing = true;
                m_keyboardNotice = stockText("TvInfo_TextInput");
                redraw();
            } else
                answer = dialogInput(pressed, touch);
        }
        if (m_shell->animating())
            redraw();
        OSSleepTicks(OSMillisecondsToTicks(16));
    }
    if (typing)
        m_screen.hideKeyboard("quit");
    bool ok = answer == 1;
    if (ok)
        result = *m_state.dialogField;
    logLine("prompt: %s", ok ? "OK" : "canceled");
    sound(ok ? Sound::Decide : Sound::Cancel);
    m_keyboardNotice.clear();
    m_state.dialogAnswer = answer;
    m_state.dialog = std::move(hiddenText);
    m_state.dialogButtons = std::move(hiddenButtons);
    m_state.dialogTitle = std::move(hiddenTitle);
    m_state.dialogField = std::move(hiddenField);
    m_state.form = std::move(hiddenForm);
    m_state.promptCursor = -1;
    m_state.promptScroll = 0;
    redraw();
    return ok;
}

void Session::askLater(const std::string& text, std::vector<std::string> buttons, std::function<void(int)> answered, const std::string& title, DialogForm form, bool check)
{
    // A titled message that's too tall for its box scrolls, as Page Information's rows do.
    if (m_extras.infoDialogs && !title.empty() && !check && !form.active() && text.find_first_not_of(" \n") != std::string::npos) {
        form = messageForm(text);
        logLine("dialog: \"%s\" up as a message that scrolls if it is taller than the box", title.c_str());
    }
    if (form.kind != DialogKind::Plain)
        logLine("dialog: the %s layout, %u buttons%s", form.kind == DialogKind::Reset ? "DFormat" : "DSelectEngine", static_cast<unsigned>(buttons.size()),
            form.kind == DialogKind::Engine ? (form.choice ? ", Yahoo! checked" : ", Google checked") : "");
    if (!check && !form.active() && noticeAlreadyWaiting(m_questions, text, buttons, title, answered)) {
        logLine("dialog: the same notice is up or waiting, not queued again");
        return;
    }
    m_questions.push_back({ text, std::move(buttons), std::move(answered), title, std::move(form), check });
    if (m_questions.size() == 1)
        showQuestion();
}

// A web page has asked the cookie jar by the time it loads. One that can't keep cookies on the card
// is either still reading its file again or gave up on it, and sign-ins go with the run either way.
void Session::checkCookieJar(const Page& page)
{
    if (m_cookieNoticeShown || page.address.compare(0, 4, "http") || Biscotti::cookiesKeptOnDisk())
        return;
    m_cookieNoticeShown = true;
    logLine("cookies: not kept on the SD card when a web page loaded, %s", m_extras.cookieNotice ? "notice up" : "no notice, BISCOTTI_WEB_COOKIE_NOTICE=0");
    if (m_extras.cookieNotice)
        askLater(ownText("Own_Notice_CookiesNotSaved"), { stockText("Dialog_Ok") }, nullptr);
}

// A settings.txt the card wouldn't take, said once a run: the settings hold until the browser closes.
void Session::checkSettingsSaved()
{
    if (m_resetWait || !m_settings.takeSaveFailure())
        return;
    logLine("settings: settings.txt not written on the SD card%s", m_settingsNoticeShown ? "" : ", notice up");
    if (m_settingsNoticeShown)
        return;
    m_settingsNoticeShown = true;
    askLater(ownText("Own_Notice_SettingsNotSaved"), { stockText("Dialog_Ok") }, nullptr);
}

// Delete All's answer, once the writer has run its job or kDeleteLoginsWaitMs went by.
void Session::checkLoginsDeleted()
{
    if (!m_deleteLoginsDone)
        return;
    bool done = m_deleteLoginsDone->load();
    if (!done && nowMs() - m_deleteLoginsAskedAt < kDeleteLoginsWaitMs)
        return;
    m_deleteLoginsDone.reset();
    bool written = done && !m_logins->takeSaveFailure();
    // The answer says what was set aside.
    m_logins->takeSetAside();
    logLine("logins: all deleted, %u saved and %u never-for-this-site sites%s", static_cast<unsigned>(m_deletedLogins), static_cast<unsigned>(m_deletedNever),
        written ? "" : done ? ", logins.bin not written" : ", the SD card writer didn't finish in time");
    askLater(deleteLoginsAnswer(written), { stockText("Dialog_Ok") }, nullptr);
}

// A logins.bin that didn't open and was set aside, and a logins.bin the card wouldn't take, each said
// once a run.
void Session::checkLoginsSaved()
{
    if (!m_logins || m_resetWait || m_deleteLoginsDone)
        return;
    if (m_logins->takeSetAside()) {
        logLine("logins: logins.bin didn't open with this console's key and was set aside as logins-unopened-*.bin");
        askLater(ownText("Own_Notice_LoginsUnreadable"), { stockText("Dialog_Ok") }, nullptr);
    }
    if (!m_logins->takeSaveFailure())
        return;
    logLine("logins: logins.bin not written on the SD card%s", m_loginsNoticeShown ? "" : ", notice up");
    if (m_loginsNoticeShown)
        return;
    m_loginsNoticeShown = true;
    askLater(ownText("Own_Notice_LoginsNotSaved"), { stockText("Dialog_Ok") }, nullptr);
}

// A bookmarks.txt the card wouldn't take, said once a run.
void Session::checkBookmarksSaved()
{
    if (m_resetWait || !m_bookmarks.takeSaveFailure())
        return;
    logLine("bookmarks: bookmarks.txt not written on the SD card%s", m_bookmarksNoticeShown ? "" : ", notice up");
    if (m_bookmarksNoticeShown)
        return;
    m_bookmarksNoticeShown = true;
    askLater(ownText("Own_Notice_BookmarksNotSaved"), { stockText("Dialog_Ok") }, nullptr);
}

// The shared folder in place of the user's own, said once a run, since bookmarks and settings then
// aren't the ones the user left.
void Session::checkAccount()
{
    if (m_accountNoticeShown || !accountUnknown)
        return;
    m_accountNoticeShown = true;
    logLine("users: the account slot isn't known, notice up");
    askLater(ownText("Own_Notice_AccountUnreadable"), { stockText("Dialog_Ok") }, nullptr);
}

void Session::showQuestion()
{
    if (m_questions.empty()) {
        m_state.dialog.clear();
        m_state.dialogButtons.clear();
        m_state.dialogTitle.clear();
        m_state.dialogCheck = false;
        m_state.form = { };
    } else {
        // A form with fields starts with the cursor on the first.
        if (m_extras.formCursor && !m_questions.front().form.fields.empty() && m_questions.front().form.cursor < 0)
            m_questions.front().form.cursor = 0;
        m_state.form = m_questions.front().form;
        m_state.dialog = m_questions.front().text;
        m_state.dialogButtons = m_questions.front().buttons;
        m_state.dialogTitle = m_questions.front().title;
        m_state.dialogCheck = m_questions.front().check;
    }
    redraw();
}

void Session::answerQuestion(int answer)
{
    if (m_questions.empty())
        return;
    auto question = std::move(m_questions.front());
    sound(answerSound(answer, static_cast<int>(question.buttons.size())));
    m_answeredForm = question.form;
    m_questions.pop_front();
    m_state.dialogAnswer = answer;
    showQuestion();
    if (question.answered)
        question.answered(answer);
}

void Session::askAuth(Page& page, const std::string& host, const std::string& realm, bool proxy)
{
    auto& flow = m_authFlows[page.id];
    if (!flow) {
        int id = page.id;
        flow = std::make_unique<AuthFlow>(AuthFlow::Hooks {
            [this, id](const std::string& user, const std::string& password) {
                if (Page* found = pageById(id))
                    found->tab->authenticate(user, password);
            },
            [this, id] {
                if (Page* found = pageById(id))
                    found->tab->cancelAuthentication();
            },
            [](const std::string& line) { logLine("%s", line.c_str()); } });
    }
    auto form = flow->request(host, realm, proxy);
    if (!form)
        return;
    // A refused Login says so before the dialog comes back, in the words the proxy settings use.
    if (flow->retry())
        askLater(stockText("Config_Proxy_InvalidChar"), { stockText("Dialog_Ok") }, nullptr);
    askLater(" ", { stockText("Dialog_CancelBtn"), stockText("Dialog_Authentication_Login") }, [this, id = page.id](int answer) {
        auto found = m_authFlows.find(id);
        if (found == m_authFlows.end() || !found->second->answer(answer, m_answeredForm))
            return;
        auto newest = found->second->newest();
        if (Page* asking = pageById(id))
            askAuth(*asking, newest.host, newest.realm, newest.proxy);
    }, stockText("Dialog_Authentication_Title"), std::move(*form));
}

bool Session::kindInput(uint32_t pressed, const Touch& touch)
{
    if (m_questions.empty() || m_questions.front().form.kind != DialogKind::Engine || m_shell->dialogOpening(nowMs()))
        return false;
    auto& form = m_questions.front().form;
    int choice = form.choice;
    if (touch.phase == Touch::Phase::Began)
        m_touchTarget = m_shell->hit(touch.x, touch.y);
    if (touch.phase == Touch::Phase::Ended && m_touchTarget.target == Target::DialogChoice) {
        auto release = m_shell->hit(touch.x, touch.y);
        if (release.target == Target::DialogChoice && release.index == m_touchTarget.index)
            choice = release.index;
    }
    choice = moveEngineChoice(choice, pressed & VPAD_BUTTON_LEFT, pressed & VPAD_BUTTON_RIGHT);
    if (choice == form.choice)
        return false;
    form.choice = m_state.form.choice = choice;
    sound(Sound::Check);
    logLine("dialog: search engine check on %s", choice == kEngineYahoo ? "Yahoo!" : "Google");
    redraw();
    return false;
}

// A tap on a field of the dialog that's up, or A with the cursor on one, brings the keyboard up for
// it. A drag over its rows and the D-pad scroll them, and the D-pad moves the cursor over a form's
// fields and buttons.
bool Session::formInput(uint32_t pressed, const Touch& touch)
{
    if (!m_state.form.active() || (!m_askForm && m_questions.empty()) || m_shell->dialogOpening(nowMs()))
        return false;
    auto& form = m_askForm ? *m_askForm : m_questions.front().form;
    int fields = static_cast<int>(form.fields.size());
    auto raiseField = [&](int index) {
        m_formEditing = index;
        m_keyboard = Keyboard::Form;
        m_keyboardPage = nullptr;
        askKeyboard("form-field", "none", form.fields[m_formEditing].text, form.fields[m_formEditing].label, 255, form.fields[m_formEditing].secret);
        m_keyboardNotice = stockText("TvInfo_TextInput");
        m_touchTarget = { };
        redraw();
    };
    // What a finger holds shows pressed, and the view state lives on the question and the shown copy.
    auto setView = [&](int scroll, int held, int cursor) {
        if (scroll == form.scroll && held == form.pressed && cursor == form.cursor)
            return;
        form.scroll = m_state.form.scroll = scroll;
        form.pressed = m_state.form.pressed = held;
        form.cursor = m_state.form.cursor = cursor;
        redraw();
    };
    if (touch.phase == Touch::Phase::Began) {
        m_touchTarget = m_shell->hit(touch.x, touch.y);
        m_formScroll.release();
        m_scrollSounds.start(form.scroll);
        m_formDragging = m_touchTarget.target == Target::DialogRows;
        if (m_touchTarget.target == Target::DialogField && m_touchTarget.index >= 0 && m_touchTarget.index < fields)
            setView(form.scroll, m_touchTarget.index, form.cursor);
    }
    if (touch.phase == Touch::Phase::Ended) {
        bool dragged = std::exchange(m_formDragging, false);
        if (dragged && form.scroll)
            logLine("form: dragged to %d of %d", form.scroll, m_shell->formMaxScroll());
        auto release = m_shell->hit(touch.x, touch.y);
        setView(form.scroll, -1, form.cursor);
        if (!dragged && m_touchTarget.target == Target::DialogField && release.target == Target::DialogField && release.index == m_touchTarget.index
            && release.index < fields) {
            raiseField(release.index);
            return true;
        }
    }
    if (m_extras.formCursor && fields) {
        bool up = pressed & VPAD_BUTTON_UP, down = pressed & VPAD_BUTTON_DOWN, left = pressed & VPAD_BUTTON_LEFT, right = pressed & VPAD_BUTTON_RIGHT;
        int buttons = static_cast<int>(m_state.dialogButtons.size());
        int cursor = form.cursor < 0 ? buttons ? fields + buttons - 1 : 0 : form.cursor;
        int moved = moveFormCursor(cursor, fields, buttons, up, down, left, right);
        if (moved != cursor) {
            logLine("form: cursor on %s %d", moved < fields ? "field" : "button", moved < fields ? moved : moved - fields);
            setView(form.scroll, form.pressed, moved);
        }
        if ((pressed & VPAD_BUTTON_A) && cursor < fields) {
            raiseField(cursor);
            return true;
        }
    }
    if (!form.rows.empty()) {
        int pixels = ((pressed & VPAD_BUTTON_DOWN ? 1 : 0) - (pressed & VPAD_BUTTON_UP ? 1 : 0)) * kFormStep;
        if (touch.phase == Touch::Phase::Moved && m_formDragging)
            pixels += m_formScroll.drag(touch.dy);
        int scroll = clampScroll(form.scroll + pixels, m_shell->formMaxScroll());
        if (pixels && scroll != form.scroll) {
            scrollSound(form.scroll, scroll, m_shell->formMaxScroll(), Sound::ScrollMessageEnd);
            if (pressed & (VPAD_BUTTON_UP | VPAD_BUTTON_DOWN))
                logLine("form: D-pad to %d of %d", scroll, m_shell->formMaxScroll());
            setView(scroll, form.pressed, form.cursor);
        }
    }
    return false;
}

// The cursor around a dialog's button comes with a button press and goes with a touch, so a dialog a
// finger opened shows none. The loops that wait on a dialog read the pad themselves and call this too.
void Session::noteDialogCursor(uint32_t pressed, const Touch& touch)
{
    bool cursor = m_state.dialogCursor;
    if (touch.phase == Touch::Phase::Began)
        cursor = false;
    else if (pressed)
        cursor = true;
    if (cursor == m_state.dialogCursor)
        return;
    m_state.dialogCursor = cursor;
    if (!m_state.dialog.empty())
        redraw();
}

int Session::dialogInput(uint32_t pressed, const Touch& touch)
{
    int answer = dialogChoice(pressed, touch);
    showDialogPress();
    return answer;
}

// A dialog button shows pressed while the touch that began on it stays on it.
void Session::showDialogPress()
{
    int held = -1;
    if (m_touching && m_touchTarget.target == Target::DialogButton) {
        auto at = m_shell->hit(m_touchX, m_touchY);
        if (at.target == Target::DialogButton && at.index == m_touchTarget.index)
            held = at.index;
    }
    if (held != m_state.dialogPressed) {
        if (m_extras.stateMotion)
            logLine("state motion: dialog button %d %s", held >= 0 ? held : m_state.dialogPressed, held >= 0 ? "held, Select" : "let go");
        m_state.dialogPressed = held;
        redraw();
    }
}

int Session::dialogChoice(uint32_t pressed, const Touch& touch)
{
    noteDialogCursor(pressed, touch);
    // The console browser takes nothing from a dialog until it's all the way up.
    if (m_shell->dialogOpening(nowMs())) {
        m_touchTarget = { };
        return -1;
    }
    int count = static_cast<int>(m_state.dialogButtons.size());
    if (pressed & VPAD_BUTTON_A) {
        // A picks the button the cursor is on, the last one when it has none of its own.
        int onButton = m_state.form.cursor - static_cast<int>(m_state.form.fields.size());
        return m_state.form.cursor >= 0 && onButton >= 0 && onButton < count ? onButton : count - 1;
    }
    if (pressed & VPAD_BUTTON_B)
        return 0;
    if (touch.phase == Touch::Phase::Began)
        m_touchTarget = m_shell->hit(touch.x, touch.y);
    if (touch.phase == Touch::Phase::Ended && m_touchTarget.target == Target::DialogButton) {
        auto release = m_shell->hit(touch.x, touch.y);
        if (release.target == Target::DialogButton && release.index == m_touchTarget.index)
            return release.index;
    }
    return -1;
}

void Session::openList(const Biscotti::Popup& popup)
{
    if (m_extras.optionCap && popup.items.size() > kMaxListItems) {
        // The console browser says so, then shows the first 500.
        Biscotti::Popup shown = popup;
        shown.items.resize(shownItems(popup.items.size()));
        if (shown.selected >= static_cast<int>(kMaxListItems))
            shown.selected = -1;
        logLine("list: %u items, showing %u", static_cast<unsigned>(popup.items.size()), static_cast<unsigned>(kMaxListItems));
        askLater(stockText("DropDownList_ItemCountOver", { std::to_string(kMaxListItems) }), { stockText("Dialog_Ok") },
            [this, shown](int) { openList(shown); });
        return;
    }
    if (m_extras.optionCap) {
        // With nothing to pick from, or one thing, it says so instead of showing the list.
        const Biscotti::PopupItem* only = nullptr;
        int options = 0;
        for (auto& item : popup.items) {
            if (item.kind == Biscotti::PopupItem::Kind::Option && item.enabled && ++options == 1)
                only = &item;
        }
        if (options < 2) {
            askLater(only ? stockText("DropDownList_SelectableItem1", { only->text }) : stockText("DropDownList_SelectableItem0"), { stockText("Dialog_Ok") },
                [this](int) { chooseListItem(-1); });
            return;
        }
    }
    m_state.list = popup.items;
    m_state.listPressed = -1;
    m_state.listChosen = popup.selected;
    int count = static_cast<int>(m_state.list.size());
    m_state.listHighlight = firstCursor(pickable(), popup.selected);
    m_state.listTop = std::clamp(m_state.listHighlight - kListRows / 2, 0, std::max(0, count - kListRows));
    logLine("list: %d items, %d chosen, %s", count, popup.selected, m_extras.dropdown ? "DropdownList" : "Biscotti Web's own");
    redraw();
}

// The console browser's question for a search with no engine picked, then the search. It has Google
// picked and no way out, so backing out of the list takes Google too.
void Session::withEngine(bool search, std::function<void()> then)
{
    if (!search || !m_settingsScreen || !m_extras.askEngine || m_settings.values().engine != SearchEngine::Unset) {
        then();
        return;
    }
    if (m_extras.stockDialogs) {
        int current = m_settings.values().engine == SearchEngine::Yahoo ? kEngineYahoo : kEngineGoogle;
        askLater(stockText("Dialog_SelectEngine"), { stockText("Dialog_Ok") }, [this, then](int) {
            int choice = m_answeredForm.choice;
            auto engine = choice == kEngineYahoo ? SearchEngine::Yahoo : SearchEngine::Google;
            m_settings.values().engine = engine;
            m_state.settings.engine = engine;
            bool saved = m_settings.save();
            logLine("search: picked %s%s", choice == kEngineYahoo ? "Yahoo!" : "Google", saved ? "" : ", settings.txt not written");
            then();
        }, { }, engineForm(current));
        return;
    }
    askLater(stockText("Dialog_SelectEngine"), { stockText("Dialog_Ok") }, [this, then](int) {
        Biscotti::Popup popup;
        popup.items.push_back({ Biscotti::PopupItem::Kind::Option, "Google" });
        popup.items.push_back({ Biscotti::PopupItem::Kind::Option, "Yahoo!" });
        popup.selected = 0;
        openList(popup);
        m_listAnswered = [this, then](int choice) {
            auto engine = choice == 1 ? SearchEngine::Yahoo : SearchEngine::Google;
            m_settings.values().engine = engine;
            m_state.settings.engine = engine;
            bool saved = m_settings.save();
            logLine("search: picked %s%s", choice == 1 ? "Yahoo!" : "Google", saved ? "" : ", settings.txt not written");
            then();
        };
    });
}

// The start page with the favorite bookmarks written into it.
std::string Session::startPage()
{
    std::string rows;
    if (m_extras.favorites) {
        std::vector<Favorite> book;
        for (int slot = 0; slot < kBookmarkSlots; ++slot) {
            if (const auto& bookmark = m_bookmarks.at(slot))
                book.push_back({ slot, bookmark->title, bookmark->url, bookmark->score, bookmark->lastVisit });
        }
        int row = 0;
        for (auto& each : favorites(std::move(book), time(nullptr))) {
            std::string icon = m_extras.siteIcons ? iconAddress(each.url) : std::string();
            rows += "<a class=\"favorite\" href=\"#favorite-" + std::to_string(each.slot) + "\" onclick=\"location.replace(this.hash);return false\" style=\"top: " + std::to_string(66 + 60 * row++) + "rem\">"
                + (icon.empty() ? std::string() : "<img class=\"icon\" alt=\"\" src=\"" + icon + "\">")
                + escapeHTML(each.title.empty() ? each.url : each.title) + "</a>\n";
        }
    }
    std::string page = startPageTemplate;
    const std::string marker = "<!-- favorites -->";
    size_t at = page.find(marker);
    if (at != std::string::npos)
        page.replace(at, marker.size(), rows);
    const std::string clockMarker = "<!-- clock -->";
    if (size_t clockAt = page.find(clockMarker); clockAt != std::string::npos)
        page.replace(clockAt, clockMarker.size(), startClockScript(wiiu_clock_zone_minutes(), StartClockFormat::active()) + startDigitsPage);
    page = startClockFill(std::move(page), startClockText(time(nullptr), wiiu_clock_zone_minutes(), StartClockFormat::active()),
        StartClockFormat::active().twelveHour);
    startPageURL = "data:text/html;charset=utf-8;base64," + base64(page);
    return startPageURL;
}

// What the start page's favorites and fold arrow make under a finger: the row's tap on landing and
// the arrow's, then Decide for a favorite or Button for the arrow on lifting, or Cancel on sliding off.
void Session::startPageSound(StartPageSound event)
{
    switch (event) {
    case StartPageSound::Down:
        uiSound(Sound::TouchOn);
        break;
    case StartPageSound::Cancel:
        uiSound(Sound::TouchCancel);
        break;
    case StartPageSound::FavoriteGo:
        uiSound(Sound::Decide);
        break;
    case StartPageSound::ArrowGo:
        uiSound(Sound::Button);
        break;
    case StartPageSound::None:
        break;
    }
}

void Session::listInput(VPADStatus& status, uint32_t pressed, const Touch& touch)
{
    if (pressed & VPAD_BUTTON_A) {
        if (selectable(m_state.listHighlight))
            chooseListItem(m_state.listHighlight);
        return;
    }
    if (pressed & VPAD_BUTTON_B) {
        // B in a player's list goes back to its settings list, a tap outside it closes both.
        m_listBackKey = m_extras.padNav;
        chooseListItem(-1);
        m_listBackKey = false;
        return;
    }
    if (status.trigger & (VPAD_BUTTON_UP | VPAD_STICK_L_EMULATION_UP))
        moveListHighlight(-1);
    if (status.trigger & (VPAD_BUTTON_DOWN | VPAD_STICK_L_EMULATION_DOWN))
        moveListHighlight(1);

    switch (touch.phase) {
    case Touch::Phase::Began:
        m_touchTarget = m_shell->hit(touch.x, touch.y);
        m_listDrag = 0;
        m_listEdge.stop();
        m_listThumb = m_extras.dropdown && DropdownGeometry(m_state.list.size()).spot(m_state.listTop, touch.x, touch.y) == ListSpot::Bar;
        break;
    case Touch::Phase::Moved:
        if (m_extras.dropdown) {
            DropdownGeometry geometry(m_state.list.size());
            if (m_listThumb) {
                scrollList(geometry.topForThumb(touch.y) - m_state.listTop);
                break;
            }
            if (int rows = touch.dragged ? 0 : m_listEdge.step(geometry.spot(m_state.listTop, touch.x, touch.y), nowMs())) {
                scrollList(rows);
                break;
            }
        }
        // Dragging the rows scrolls them, a row at a time.
        if (touch.dragged && m_touchTarget.target == Target::ListRow) {
            m_listDrag += touch.dy;
            int rows = m_listDrag / kListRowHeight;
            if (rows) {
                m_listDrag -= rows * kListRowHeight;
                scrollList(-rows);
            }
        }
        break;
    case Touch::Phase::Ended: {
        bool held = m_listThumb || m_listEdge.scrolled();
        m_listThumb = false;
        m_listEdge.stop();
        if (touch.dragged || held)
            break;
        auto release = m_shell->hit(touch.x, touch.y);
        if (release.target == Target::ListRow && m_touchTarget.target == Target::ListRow && release.index == m_touchTarget.index && selectable(release.index))
            chooseListItem(release.index);
        else if (release.target == Target::Outside && m_touchTarget.target == Target::Outside)
            chooseListItem(-1);
        break;
    }
    case Touch::Phase::None:
        break;
    }
    // A row shows pressed while the touch that began on it stays on it, and the thumb while it's held.
    int row = -1;
    if (m_touching && m_extras.dropdown && !touch.dragged && m_touchTarget.target == Target::ListRow && selectable(m_touchTarget.index)) {
        auto at = m_shell->hit(m_touchX, m_touchY);
        if (at.target == Target::ListRow && at.index == m_touchTarget.index)
            row = at.index;
    }
    bool thumb = m_touching && m_listThumb;
    if (row != m_state.listPressed || thumb != m_state.listThumb) {
        if (m_extras.stateMotion)
            logLine("state motion: list %s %s", thumb || m_state.listThumb ? "thumb" : "row", row >= 0 || thumb ? "held, Select" : "let go");
        m_state.listPressed = row;
        m_state.listThumb = thumb;
        redraw();
    }
}

bool Session::selectable(int index) const
{
    if (index < 0 || index >= static_cast<int>(m_state.list.size()))
        return false;
    auto& item = m_state.list[index];
    return item.kind == Biscotti::PopupItem::Kind::Option && item.enabled;
}

std::vector<bool> Session::pickable() const
{
    std::vector<bool> pickable;
    for (int index = 0; index < static_cast<int>(m_state.list.size()); ++index)
        pickable.push_back(selectable(index));
    return pickable;
}

void Session::moveListHighlight(int direction)
{
    int index = nextPickable(pickable(), m_state.listHighlight, direction);
    if (index == m_state.listHighlight)
        return;
    m_state.listHighlight = index;
    m_state.listTop = DropdownGeometry(m_state.list.size()).topShowing(index, m_state.listTop);
    redraw();
}

void Session::scrollList(int rows)
{
    int count = static_cast<int>(m_state.list.size());
    int top = std::clamp(m_state.listTop + rows, 0, std::max(0, count - kListRows));
    if (top == m_state.listTop)
        return;
    m_state.listTop = top;
    redraw();
}

void Session::chooseListItem(int index)
{
    m_state.listPicked = index >= 0;
    m_state.list.clear();
    m_state.listPressed = -1;
    m_state.listThumb = false;
    redraw();
    if (auto answered = std::exchange(m_listAnswered, nullptr))
        answered(index);
    else
        current().tab->choosePopupItem(index);
}

// The long-press menu for what's under a GamePad point on the page: nothing comes up over plain
// text or a field.
void Session::openHoldMenu(int x, int y)
{
    auto rect = m_screen.pageRect(false);
    if (rect.width <= 0 || rect.height <= 0)
        return;
    m_heldX = (x - rect.x) * m_width / rect.width;
    m_heldY = (y - rect.y) * m_height / rect.height;
    m_holdHit = current().tab->hitTest(m_heldX, m_heldY);
    MenuTarget target { !m_holdHit.link.empty(), !m_holdHit.image.empty(), m_holdHit.video };
    auto items = menuItems(target, m_viewer != nullptr, m_pages.size() < kMaxTabs);
    logLine("hold menu: %s%s%s at %d,%d, %d entries", target.link ? "link " : "", target.image ? "image " : "", target.video ? "video " : "",
        m_heldX, m_heldY, static_cast<int>(items.size()));
    if (items.empty()) {
        bool selecting = false;
        if (m_selectionBar && !m_holdHit.editable) {
            TabSelection engine(*current().tab);
            if (m_selection.held(engine, m_heldX, m_heldY)) {
                m_selectionPage = current().id;
                m_selectionAddress = current().address;
                sound(Sound::TouchOn);
                logLine("text select: a word at %d,%d, sliding", m_heldX, m_heldY);
                selecting = true;
            } else
                logLine("text select: nothing to select at %d,%d", m_heldX, m_heldY);
        }
        if (!selecting && m_findBar && m_extras.findHold && !m_holdHit.editable && !m_find.active() && m_keyboard == Keyboard::None
            && mode() == Mode::Page) {
            logLine("find: held on nothing at %d,%d, asking for a term", m_heldX, m_heldY);
            showKeyboard(Keyboard::Find, m_find.term(), ownText("Own_Keyboard_FindGuide"));
            m_keyboardPage = &current();
        }
        return;
    }
    sound(Sound::TouchOn);
    m_holdMenu->open(std::move(items), nowMs());
    ++m_state.pageOverlay;
    redraw();
}

void Session::holdMenuInput(VPADStatus& status, uint32_t pressed, const Touch& touch)
{
    auto& menu = m_holdMenu->model();
    int cursor = menu.cursor();
    if (status.trigger & (VPAD_BUTTON_UP | VPAD_STICK_L_EMULATION_UP))
        menu.move(-1);
    if (status.trigger & (VPAD_BUTTON_DOWN | VPAD_STICK_L_EMULATION_DOWN))
        menu.move(1);
    auto pick = menu.press(pressed & VPAD_BUTTON_A, pressed & VPAD_BUTTON_B);
    if (touch.phase == Touch::Phase::Began)
        menu.touchDown(touch.x, touch.y);
    else if (touch.phase == Touch::Phase::Moved)
        menu.touchMove(touch.x, touch.y);
    else if (touch.phase == Touch::Phase::Ended && pick == ContextMenu::Pick::None)
        pick = menu.touchUp(touch.x, touch.y);
    if (pick != ContextMenu::Pick::None) {
        bool chose = pick == ContextMenu::Pick::Chosen;
        m_holdMenu->leave(chose, nowMs());
        sound(chose ? Sound::Decide : Sound::Cancel);
        logLine("hold menu: %s", chose ? menuName(menu.chosen()) : "closed");
        if (chose)
            holdMenuChose(menu.chosen());
    }
    if (pick != ContextMenu::Pick::None || cursor != menu.cursor() || touch.phase != Touch::Phase::None) {
        ++m_state.pageOverlay;
        redraw();
    }
}

void Session::holdMenuChose(MenuEntry entry)
{
    Page& page = current();
    switch (entry) {
    case MenuEntry::NewTab: {
        if (m_pages.size() >= kMaxTabs) {
            if (m_extras.uiSoundsExtra)
                sound(Sound::Refused);
            return;
        }
        // It opens behind the tab showing, and the strip shows a moment to say so.
        Page& opened = openTab();
        load(opened, m_holdHit.link);
        m_state.tabStrip = true;
        m_stripCloseAt = nowMs() + kStripShown;
        redraw();
        break;
    }
    case MenuEntry::ImagePreview:
        openImageViewer(m_holdHit.image);
        break;
    case MenuEntry::PlayInline: {
        for (auto& element : page.tab->mediaElements()) {
            auto& box = element.box;
            if (m_heldX < box.x || m_heldY < box.y || m_heldX >= box.x + box.width || m_heldY >= box.y + box.height)
                continue;
            page.tab->mediaCommand(element.id, Biscotti::MediaCommand::Play, 0, Biscotti::MediaInput::Touch);
            return;
        }
        logLine("hold menu: no video under %d,%d any more", m_heldX, m_heldY);
        break;
    }
    }
}

// Image Preview takes the page's place on both screens. The tab showing stops painting until it's
// back.
void Session::openImageViewer(const std::string& url)
{
    if (!m_viewer)
        return;
    double now = nowMs();
    if (!m_viewer->open(url, current().tab->url(), m_width, m_height, m_screen.pagePixels(), m_screen.pageStride(), now)) {
        logLine("viewer: not an address it loads, %u characters", static_cast<unsigned>(url.size()));
        return;
    }
    logLine("viewer: loading an image address of %u characters", static_cast<unsigned>(url.size()));
    m_viewerOpened = now;
    m_viewerTouch = ViewerButton::None;
    current().tab->setVisible(false);
    m_state.viewer = true;
    placeImageViewer();
}

// The picture is on both screens, or on the TV alone with the GamePad's page taken off.
void Session::placeImageViewer()
{
    if (m_viewer->tvOnly())
        m_screen.setPageRect(false, { });
    else
        m_screen.setPageRect(false, { 0, 0, kGamePadWidth, kGamePadHeight });
    ++m_state.pageOverlay;
    redraw();
}

// The bar slides out before the viewer goes, when the state motion is on.
void Session::startViewerClose(const char* why, bool key)
{
    if (!m_extras.stateMotion) {
        closeImageViewer(why);
        return;
    }
    if (m_viewer->closing())
        return;
    m_viewerCloseWhy = why;
    m_viewer->beginClose(key, nowMs());
    logLine("state motion: viewer %s, the bar slides out over FrameOut", key ? "closed from a button, KeyDecide" : "closed, Decide");
    ++m_state.pageOverlay;
    redraw();
}

void Session::closeImageViewer(const char* why)
{
    if (!m_viewer || !m_viewer->isOpen())
        return;
    m_viewer->close();
    logLine("viewer: closed, %s", why);
    m_state.viewer = false;
    current().tab->setVisible(true);
    placePage();
    ++m_state.pageOverlay;
    redraw();
}

void Session::viewerZoom(int direction)
{
    if (!m_viewer->zoom(direction))
        return;
    bool limit = direction > 0 ? !m_viewer->enabled(ViewerButton::ZoomIn) : !m_viewer->enabled(ViewerButton::ZoomOut);
    // The bar's own zoom sounds go with the extra sounds, the page's zoom sounds without them.
    bool bar = m_extras.uiSoundsExtra && !limit;
    if (bar)
        sound(direction > 0 ? Sound::BarZoomIn : Sound::BarZoomOut);
    else
        sound(direction > 0 ? (limit ? Sound::ZoomInLimit : Sound::ZoomIn) : (limit ? Sound::ZoomOutLimit : Sound::ZoomOut));
    logLine("viewer: zoom %.1fx%s", m_viewer->scale(), bar ? ", the bar's zoom sound" : "");
}

void Session::viewerInput(const VPADStatus& status, uint32_t pressed, const Touch& touch)
{
    if (m_viewer->closing())
        return;
    if (pressed & VPAD_BUTTON_B) {
        sound(Sound::Cancel);
        startViewerClose("B", true);
        return;
    }
    bool padMoved = false;
    if (m_extras.padNav) {
        // The left stick and the D-pad pan the picture to look that way, the picture moving the other way, and -/+ and the
        // right stick pushed up or down zoom, the stick once for each push.
        double frames = navFrames();
        double stickX;
        double stickY;
        stickPosition(status.leftStick, stickX, stickY);
        double zoomX;
        double zoomY;
        stickPosition(status.rightStick, zoomX, zoomY);
        int dx = static_cast<int>(std::lround(-stickPixels(stickX, frames, kViewerStickSpeed)));
        int dy = static_cast<int>(std::lround(stickPixels(stickY, frames, kViewerStickSpeed)));
        dx += (status.trigger & VPAD_BUTTON_LEFT ? kViewerPanStep : 0) - (status.trigger & VPAD_BUTTON_RIGHT ? kViewerPanStep : 0);
        dy += (status.trigger & VPAD_BUTTON_UP ? kViewerPanStep : 0) - (status.trigger & VPAD_BUTTON_DOWN ? kViewerPanStep : 0);
        if ((dx || dy) && !m_touching) {
            m_viewer->pan(dx, dy);
            padMoved = true;
        }
        int push = zoomY > 0.6 ? 1 : zoomY < -0.6 ? -1 : 0;
        if (std::fabs(zoomY) < 0.3)
            m_viewerStickZoom = 0;
        else if (push && push != m_viewerStickZoom) {
            m_viewerStickZoom = push;
            viewerZoom(push);
            padMoved = true;
        }
        if (pressed & VPAD_BUTTON_PLUS) {
            viewerZoom(1);
            padMoved = true;
        }
        if (pressed & VPAD_BUTTON_MINUS) {
            viewerZoom(-1);
            padMoved = true;
        }
    }
    switch (touch.phase) {
    case Touch::Phase::Began: {
        auto button = viewerButtonAt(touch.x, touch.y, m_viewer->tvOnly());
        m_viewerTouch = m_viewer->enabled(button) ? button : ViewerButton::None;
        if (m_viewerTouch != ViewerButton::None)
            sound(Sound::TouchOn);
        break;
    }
    case Touch::Phase::Moved:
        if (m_viewerTouch == ViewerButton::None && touch.dragged)
            m_viewer->pan(touch.dx, touch.dy);
        break;
    case Touch::Phase::Ended: {
        auto button = std::exchange(m_viewerTouch, ViewerButton::None);
        if (button == ViewerButton::None || viewerButtonAt(touch.x, touch.y, m_viewer->tvOnly()) != button)
            break;
        if (button == ViewerButton::Close) {
            sound(Sound::Decide);
            startViewerClose("Close", false);
            return;
        }
        if (m_extras.stateMotion) {
            m_viewer->decided(button);
            if (m_stateLogs < 24) {
                ++m_stateLogs;
                logLine("state motion: viewer button %d used, Decide", static_cast<int>(button));
            }
        }
        if (button == ViewerButton::CopyUrl) {
            bool kept = m_clipboard.set(m_viewer->url());
            sound(Sound::Copy);
            logLine("viewer: Copy Image Location, %u bytes kept", kept ? static_cast<unsigned>(m_clipboard.text().size()) : 0u);
            break;
        }
        if (button == ViewerButton::Display) {
            if (m_viewer->toggleDisplay(nowMs())) {
                playCues({ Present::MediaControls::Cue::Display });
                logLine("viewer: Display, the picture on %s", m_viewer->tvOnly() ? "the TV alone, the bar along the GamePad's top" : "both screens");
                placeImageViewer();
            }
            break;
        }
        viewerZoom(button == ViewerButton::ZoomIn ? 1 : -1);
        break;
    }
    case Touch::Phase::None:
        break;
    }
    m_viewer->setPressed(m_viewerTouch);
    if (touch.phase != Touch::Phase::None || padMoved) {
        ++m_state.pageOverlay;
        redraw();
    }
}

// Manual mode follows the page showing: on while it's the manual, with the TV's guide while the
// curtain is open, and the toolbar off with the browser's when the left stick hides it.
void Session::runManual()
{
    if (!m_manual)
        return;
    double now = nowMs();
    bool in = !m_player->isOpen() && !(m_viewer && m_viewer->isOpen()) && isPackedPage(current().tab->url(), m_manualAddress);
    if (in != m_manual->active()) {
        if (in) {
            m_manual->enter(now);
            logLine("manual mode: on, ToolbarMnl in the toolbar's place, the key guide on the TV");
        } else {
            m_manual->leave(now);
            m_manualTouch = ManualButton::None;
            logLine("manual mode: off");
        }
    }
    bool changed = m_state.manual != in;
    m_state.manual = in;
    m_manual->setHidden(m_state.toolbarHidden, now);
    if (m_manual->active())
        m_manual->setGuide(!m_state.curtain, now);
    bool moving = m_manual->moving(now);
    if (moving || m_manualMoving || changed) {
        ++m_state.pageOverlay;
        redraw();
    }
    m_manualMoving = moving;
}

// Y is Contents and B or L Back, and a touch that starts on one of the toolbar's buttons is the
// toolbar's until it lifts. True while the touch is the toolbar's, with the keys it used taken out
// of pressed either way.
bool Session::manualInput(uint32_t& pressed, const Touch& touch)
{
    double now = nowMs();
    if (pressed & VPAD_BUTTON_Y) {
        pressed &= ~VPAD_BUTTON_Y;
        m_manual->keyed(ManualButton::Contents, now);
        manualButton(ManualButton::Contents, true);
    }
    if (pressed & (VPAD_BUTTON_B | VPAD_BUTTON_L)) {
        pressed &= ~(VPAD_BUTTON_B | VPAD_BUTTON_L);
        if (m_manual->depth() > 0)
            m_manual->keyed(ManualButton::Back, now);
        manualButton(ManualButton::Back, true);
    }
    switch (touch.phase) {
    case Touch::Phase::Began:
        m_manualTouch = m_manual->hit(touch.x, touch.y);
        if (m_manualTouch == ManualButton::None)
            return false;
        sound(Sound::TouchOn);
        m_manual->setPressed(m_manualTouch, now);
        return true;
    case Touch::Phase::Moved:
        if (m_manualTouch == ManualButton::None)
            return false;
        m_manual->setPressed(m_manual->hit(touch.x, touch.y) == m_manualTouch ? m_manualTouch : ManualButton::None, now);
        return true;
    case Touch::Phase::Ended: {
        auto button = std::exchange(m_manualTouch, ManualButton::None);
        if (button == ManualButton::None)
            return false;
        if (m_manual->hit(touch.x, touch.y) == button) {
            m_manual->decided(button, now);
            manualButton(button, false);
        } else {
            m_manual->setPressed(ManualButton::None, now);
            sound(Sound::ToolbarTouchCancel);
        }
        return true;
    }
    case Touch::Phase::None:
        break;
    }
    return m_manualTouch != ManualButton::None;
}

// Contents opens the list, Close goes back to the page the manual was opened from, and Back undoes
// the last jump. Back with no jump to undo stays in the manual and the page gives the way B does
// with nothing to go back to.
void Session::manualButton(ManualButton button, bool key)
{
    double now = nowMs();
    switch (button) {
    case ManualButton::Contents:
        sound(Sound::Bookmarks);
        m_manual->openToc(now);
        m_tocTouch = ManualScreen::kTocNone;
        logLine("manual: Contents open, %d headings, from %s", m_manual->toc().count(), key ? "Y" : "a touch");
        break;
    case ManualButton::Close:
        logLine("manual: Close, back to the page it was opened from");
        if (current().tab->canGoBack())
            activate({ Target::Back, -1 });
        else
            activate({ Target::StartPage, -1 });
        break;
    case ManualButton::Back: {
        auto back = manualBack(m_manual->depth(), m_limited && m_limitedAt == m_manualBounceAt, key, m_extras.padNav);
        if (back == ManualBack::Close) {
            logLine("manual: B again while the page gives, closing the manual");
            manualButton(ManualButton::Close, key);
            return;
        }
        if (m_manual->depth() > 0) {
            sound(Sound::Button);
            current().tab->view().runJavaScript(manualBackScript());
            m_manual->setDepth(m_manual->depth() - 1, now);
            logLine("manual: Back, %d jumps left to undo", m_manual->depth());
        } else if (!m_limited) {
            sound(Sound::Refused);
            m_limited = true;
            m_limitedAnim = browser_ui::Desk::Anim_PrevLimited;
            m_limitedAt = now;
            m_manualBounceAt = now;
            logLine("manual: Back with no jump to undo, the page gives and stays");
        }
        break;
    }
    case ManualButton::None:
        break;
    }
    ++m_state.pageOverlay;
    redraw();
}

// Scrolls the manual to a heading, keeping where it was for Back, and closes the list.
void Session::manualJump(int row)
{
    double now = nowMs();
    const auto& headings = m_manual->headings();
    if (row < 0 || row >= static_cast<int>(headings.size()))
        return;
    sound(Sound::Decide);
    m_manual->tocDecided(row, now);
    current().tab->view().runJavaScript(manualJumpScript(headings[row].id));
    m_manual->setDepth(m_manual->depth() + 1, now);
    m_manual->closeToc(now);
    logLine("manual: jumped to #%s from Contents, %d jumps to undo with Back", headings[row].id.c_str(), m_manual->depth());
}

// With the contents up: the D-pad or the stick moves the cursor and A takes its row, B or Y closes
// it. A tap takes a row or the close button, a tap on the dimmed page closes it, and a drag on the
// list scrolls it a row at a time.
void Session::manualTocInput(uint32_t pressed, const Touch& touch)
{
    double now = nowMs();
    auto& list = m_manual->toc();
    int step = (pressed & (VPAD_BUTTON_DOWN | VPAD_STICK_L_EMULATION_DOWN)) ? 1 : (pressed & (VPAD_BUTTON_UP | VPAD_STICK_L_EMULATION_UP)) ? -1 : 0;
    if (step) {
        if (list.move(step))
            sound(Sound::ScrollClick);
        else
            m_manual->tocLimit(now);
    }
    if (pressed & VPAD_BUTTON_A)
        manualJump(list.cursor());
    else if (pressed & (VPAD_BUTTON_B | VPAD_BUTTON_Y)) {
        sound(Sound::Cancel);
        m_manual->closeToc(now);
        logLine("manual: Contents closed from %s", pressed & VPAD_BUTTON_B ? "B" : "Y");
    }
    switch (touch.phase) {
    case Touch::Phase::Began:
        m_tocTouch = m_manual->tocHit(touch.x, touch.y);
        m_tocDragging = m_manual->inTocScroll(touch.x, touch.y);
        m_tocDragY = 0;
        if (m_tocTouch >= 0)
            list.pick(m_tocTouch);
        break;
    case Touch::Phase::Moved:
        if (m_tocDragging && touch.dragged) {
            // A finger going up brings later rows up.
            m_tocDragY += touch.dy;
            constexpr int kRowPixels = 42;
            while (m_tocDragY <= -kRowPixels || m_tocDragY >= kRowPixels) {
                int rows = m_tocDragY < 0 ? 1 : -1;
                m_tocDragY += rows * kRowPixels;
                if (!list.scroll(rows))
                    m_manual->tocLimit(now);
            }
        }
        break;
    case Touch::Phase::Ended: {
        int began = std::exchange(m_tocTouch, ManualScreen::kTocNone);
        if (touch.dragged)
            break;
        int at = m_manual->tocHit(touch.x, touch.y);
        if (at != began)
            break;
        if (at >= 0)
            manualJump(at);
        else if (at == ManualScreen::kTocClose || at == ManualScreen::kTocOutside) {
            sound(Sound::Cancel);
            m_manual->closeToc(now);
            logLine("manual: Contents closed from a tap %s", at == ManualScreen::kTocClose ? "on its close button" : "on the page");
        }
        break;
    }
    case Touch::Phase::None:
        break;
    }
    if (pressed || touch.phase != Touch::Phase::None) {
        ++m_state.pageOverlay;
        redraw();
    }
}

// Moves the menu's and the viewer's animations on, and says how the viewer's load went.
void Session::runHoldMenu()
{
    if (!m_holdMenu)
        return;
    double now = nowMs();
    bool moving = m_holdMenu->moving(now);
    if (m_viewer && m_viewer->isOpen() && m_viewer->closeDone(now)) {
        closeImageViewer(m_viewerCloseWhy);
        return;
    }
    if (m_viewer && m_viewer->isOpen()) {
        moving = moving || m_viewer->moving(now);
        if (m_viewer->poll()) {
            if (m_viewer->load() == ImageLoad::Loaded)
                logLine("viewer: loaded %dx%d in %.0f ms", m_viewer->imageWidth(), m_viewer->imageHeight(), now - m_viewerOpened);
            else {
                logLine("viewer: the image didn't load, %.0f ms", now - m_viewerOpened);
                askLater(stockText("ErrorMessage_IV_CannotShowImage"), { stockText("Dialog_Ok") }, [this](int) { closeImageViewer("the image didn't load"); });
            }
            moving = true;
        }
    }
    if (moving || m_holdMenuMoving) {
        ++m_state.pageOverlay;
        redraw();
    }
    m_holdMenuMoving = moving;
}

// The frame plays In where a D-pad press lands focus, follows its element as the page scrolls and
// zooms, and plays Out when focus goes or the page is touched. Draws only while its pose changes.
void Session::runFocusFrame()
{
    if (!m_focusFrame)
        return;
    double now = nowMs();
    bool pressed = std::exchange(m_focusPressed, false);
    Biscotti::Rect rect;
    bool have = (pressed || m_focusFrame->shown()) && mode() == Mode::Page && current().tab->focusedRect(rect);
    bool touched = m_touching && m_touchTarget.target == Target::Page;
    ViewRect element { rect.x, rect.y, rect.width, rect.height };
    if (m_focusFrame->update(have, element, pressed, touched, now))
        logLine("focus frame: on an element %dx%d at %d,%d", rect.width, rect.height, rect.x, rect.y);
    // The engine brings a focused element into its whole view, so one at its bottom lands under the
    // toolbar on the GamePad. The page goes up by what's under, lifting at the end of the scroll.
    auto box = m_screen.pageRect(false);
    if (pressed && have && !m_state.toolbarHidden && !m_betweenBars && box.height > 0 && m_height > 0) {
        int top = box.y + rect.y * box.height / m_height;
        int bottom = box.y + (rect.y + rect.height) * box.height / m_height;
        int toolbarTop = kGamePadHeight - kToolbarHeight;
        double up = keyboardLift(top, bottom, toolbarTop, kKeyboardMargin, kTopBarHeight, kGamePadHeight, toolbarTop);
        if (up > 0) {
            logLine("focus frame: element under the toolbar at GamePad rows %d to %d, the page goes up %.0f px", top, bottom, up);
            scrollGamePad(0, up);
        }
    }
    auto pose = m_focusFrame->pose(now);
    bool changed = pose.drawn != m_focusPose.drawn || pose.out != m_focusPose.out || pose.frame != m_focusPose.frame || !(pose.rect == m_focusPose.rect);
    m_focusPose = pose;
    if (changed) {
        ++m_state.pageOverlay;
        redraw();
    }
}

// What the touch that just began lands on, for the shade and the corner marks to draw around.
void Session::beginPointed(int x, int y)
{
    if (!m_linkShade && !m_selectFrame)
        return;
    auto rect = m_screen.pageRect(false);
    if (rect.width <= 0 || rect.height <= 0)
        return;
    int pageX = (x - rect.x) * m_width / rect.width;
    int pageY = (y - rect.y) * m_height / rect.height;
    Biscotti::Rect box;
    switch (current().tab->pointedAt(pageX, pageY, box)) {
    case Biscotti::Tab::Pointed::Link:
        m_pointedKind = PointedKind::Link;
        break;
    case Biscotti::Tab::Pointed::Control:
        m_pointedKind = PointedKind::Control;
        break;
    case Biscotti::Tab::Pointed::None:
        return;
    }
    m_pointedRect = { box.x, box.y, box.width, box.height };
}

// The shade and the corner marks play from a touch's start on a link or a control until the finger
// lifts, drags the page or holds long enough for the menu. Each draws only while its pose changes,
// and the marks' shimmer changes every loop.
void Session::runPointedFrames()
{
    if (!m_linkShade && !m_selectFrame)
        return;
    double now = nowMs();
    bool down = m_touching && m_touchMode == Mode::Page && mode() == Mode::Page && m_touchTarget.target == Target::Page && !m_dragging
        && !m_longPress.fired();
    bool redrawNow = false;
    if (m_linkShade) {
        if (m_linkShade->update(down && wantsShade(m_pointedKind), m_pointedRect, now))
            logLine("link shade: on a link %dx%d at %d,%d", m_pointedRect.width, m_pointedRect.height, m_pointedRect.x, m_pointedRect.y);
        auto pose = m_linkShade->pose(now);
        if (pose.phase == PointedPhase::Hold)
            pose.frame = 0;
        redrawNow |= !(pose == m_shadePose);
        m_shadePose = pose;
    }
    if (m_selectFrame) {
        if (m_selectFrame->update(down && wantsSelectFrame(m_pointedKind), m_pointedRect, now))
            logLine("select frame: on a control %dx%d at %d,%d", m_pointedRect.width, m_pointedRect.height, m_pointedRect.x, m_pointedRect.y);
        auto pose = m_selectFrame->pose(now);
        redrawNow |= !(pose == m_selectPose);
        m_selectPose = pose;
    }
    if (redrawNow) {
        ++m_state.pageOverlay;
        redraw();
    }
}

// A tap that pairs with the one before zooms instead of clicking, unless it's on a link or a field,
// where both taps stay clicks.
bool Session::doubleTapZoom(int x, int y)
{
    if (!m_doubleTapOn)
        return false;
    Page& page = current();
    if (!m_doubleTap.tap(x, y, page.id, m_touchDownAt, nowMs()))
        return false;
    if (zoomIgnored(page, "double tap"))
        return false;
    auto rect = m_screen.pageRect(false);
    if (rect.width <= 0 || rect.height <= 0)
        return false;
    int pageX = (x - rect.x) * m_width / rect.width;
    int pageY = (y - rect.y) * m_height / rect.height;
    auto hit = page.tab->hitTest(pageX, pageY);
    if (!hit.link.empty() || hit.editable) {
        logPage(page, "double tap: a click, on a %s", hit.editable ? "field" : "link");
        return false;
    }
    double from = zoomOf(page);
    double fit = std::clamp(fitZoom(), kZoomMin, kZoomMax);
    Biscotti::Rect block;
    int width = page.tab->blockAt(pageX, pageY, block) ? block.width : 0;
    auto& ease = page.tapZoom;
    auto zoom = tapZoom(from, fit, kZoomMax, width, m_width, ease.zoomedTo, ease.zoomedFrom);
    if (zoom.kind == TapZoom::Kind::None) {
        logPage(page, "double tap: nothing to zoom, block %d wide at %.2f", width, from);
        return false;
    }
    bool in = zoom.kind == TapZoom::Kind::In;
    page.zoomStart = 0;
    page.zoomSpeed = 0;
    ease.from = from;
    ease.to = zoom.to;
    ease.start = nowMs();
    ease.anchorX = tapZoomAnchor(from, zoom.to, block.x, width, pageX, m_width);
    ease.anchorY = pageY;
    ease.zoomedTo = in ? zoom.to : 0;
    ease.zoomedFrom = in ? from : 0;
    sound(in ? Sound::ZoomIn : Sound::ZoomOut);
    logPage(page, "double tap: zoom %s %.2f to %.2f, block %d wide", in ? "in" : "out", from, zoom.to, width);
    return true;
}

// A double tap's zoom, until a button or the right stick takes over.
void Session::runTapZoom()
{
    Page& page = current();
    auto& ease = page.tapZoom;
    if (!ease.running())
        return;
    if (page.zoomStart > 0 || page.zoomSpeed != 0) {
        ease.start = 0;
        return;
    }
    page.zoom = ease.step(nowMs(), kZoomFrames);
    page.tab->setScale(page.zoom / fitZoom(), ease.anchorX, ease.anchorY);
    redraw();
}

// While text is selected, sliding takes in words and the bar takes touches on Copy and Search. A
// touch anywhere else ends it and goes on as usual. True when the touch was the selection's.
bool Session::selectionTouch(const Touch& touch)
{
    using State = TextSelection::State;
    if (!m_selectionBar || m_selection.state() == State::None)
        return false;
    Page* page = pageById(m_selectionPage);
    if (page != &current()) {
        endSelection("the tab changed");
        return false;
    }
    TabSelection engine(*page->tab);
    if (m_selection.state() == State::Sliding) {
        auto rect = m_screen.pageRect(false);
        if (touch.phase == Touch::Phase::Moved && rect.width > 0 && rect.height > 0) {
            int x = std::clamp((touch.x - rect.x) * m_width / rect.width, 0, m_width - 1);
            int y = std::clamp((touch.y - rect.y) * m_height / rect.height, 0, m_height - 1);
            m_selection.slide(engine, x, y);
            return true;
        }
        if (touch.phase != Touch::Phase::Ended)
            return true;
        m_selection.lifted(engine);
        if (m_selection.state() == State::Shown) {
            m_selectionBar->show(nowMs());
            logLine("text select: %u bytes, Copy and Search up", static_cast<unsigned>(engine.selectedText().size()));
        } else
            logLine("text select: ended, nothing selected");
        // The usual lift goes on, and the long press keeps it from being a tap.
        return false;
    }
    auto button = m_selectionBar->hit(touch.x, touch.y);
    switch (touch.phase) {
    case Touch::Phase::Began:
        if (button == SelectionBar::Button::None) {
            endSelection("a touch elsewhere");
            return false;
        }
        m_selTouch = button;
        m_selectionBar->setPressed(button);
        sound(Sound::TouchOn);
        return true;
    case Touch::Phase::Moved:
        if (m_selTouch == SelectionBar::Button::None)
            return false;
        m_selectionBar->setPressed(button == m_selTouch ? button : SelectionBar::Button::None);
        return true;
    case Touch::Phase::Ended:
        if (m_selTouch == SelectionBar::Button::None)
            return false;
        if (button == std::exchange(m_selTouch, SelectionBar::Button::None))
            selectionChose(button);
        else
            m_selectionBar->setPressed(SelectionBar::Button::None);
        return true;
    case Touch::Phase::None:
        break;
    }
    return false;
}

void Session::endSelection(const char* why)
{
    if (m_selection.state() == TextSelection::State::None)
        return;
    if (Page* page = pageById(m_selectionPage)) {
        TabSelection engine(*page->tab);
        m_selection.end(engine);
    } else
        m_selection.forget();
    m_selTouch = SelectionBar::Button::None;
    m_selectionBar->hide(SelectionBar::Button::None, nowMs());
    logLine("text select: ended, %s", why);
}

// Copy keeps the text for the rest of the run. Search looks it up in a new tab behind this one, or in
// this one with no room for another.
void Session::selectionChose(SelectionBar::Button button)
{
    Page* page = pageById(m_selectionPage);
    if (!page) {
        endSelection("the tab went");
        return;
    }
    TabSelection engine(*page->tab);
    std::string text = m_selection.take(engine);
    m_selectionBar->hide(button, nowMs());
    if (button == SelectionBar::Button::Copy) {
        bool kept = m_clipboard.set(text);
        sound(Sound::Copy);
        logLine("text select: Copy, %u bytes kept", kept ? static_cast<unsigned>(m_clipboard.text().size()) : 0u);
        return;
    }
    std::string terms = searchTerms(text, 1024);
    if (terms.empty()) {
        logLine("text select: Search, nothing to search for");
        return;
    }
    bool tab = m_pages.size() < kMaxTabs;
    sound(tab ? Sound::WordSearchTab : Sound::WordSearch);
    logLine("text select: Search, %u bytes, in %s", static_cast<unsigned>(terms.size()), tab ? "a new tab" : "this tab, no room for another");
    withEngine(true, [this, terms] {
        std::string url = searchURL(terms, m_settings.values().engine);
        if (m_pages.size() >= kMaxTabs) {
            load(current(), url);
            return;
        }
        Page& opened = openTab();
        load(opened, url);
        m_state.tabStrip = true;
        m_stripCloseAt = nowMs() + kStripShown;
        redraw();
    });
}

// Ends a selection whose page went away, moved on or went under a screen, and draws the bar while
// it's up or moving.
void Session::runSelection()
{
    if (!m_selectionBar)
        return;
    if (m_selection.state() != TextSelection::State::None) {
        Page* page = pageById(m_selectionPage);
        if (page != &current())
            endSelection("the tab changed");
        else if (page->address != m_selectionAddress)
            endSelection("the page changed");
        else if (mode() != Mode::Page)
            endSelection("a screen came up");
    }
    bool moving = m_selectionBar->moving(nowMs());
    if (moving || m_selectionMoving) {
        ++m_state.pageOverlay;
        redraw();
    }
    m_selectionMoving = moving;
}

// Counts the term, selects the first place and puts Previous and Next up. A term that isn't on the page
// leaves them up with 0/0.
void Session::findBegin(const std::string& term)
{
    Page& page = current();
    TabFind engine(*page.tab);
    m_find.begin(engine, term, nowMs());
    m_findPage = page.id;
    m_findAddress = page.address;
    m_findLoads = page.loads;
    m_findTouch = SelectionBar::Button::None;
    findLabels();
    m_findBar->show(nowMs());
    logLine("find: %u bytes, %u place%s on the page", static_cast<unsigned>(term.size()), m_find.hits(), m_find.hits() == 1 ? "" : "s");
}

void Session::findLabels()
{
    m_findBar->setLabels(ownText("Own_Find_PreviousBtn"), ownText("Own_Find_NextCountBtn", { m_find.label() }));
}

void Session::endFind(const char* why)
{
    if (!m_find.active())
        return;
    if (Page* page = pageById(m_findPage)) {
        TabFind engine(*page->tab);
        m_find.end(engine);
    } else {
        // The tab and its find went together.
        struct Gone : FindEngine {
            unsigned count(const std::string&) override { return 0; }
            bool next(const std::string&, bool) override { return false; }
            void clear() override { }
        } gone;
        m_find.end(gone);
    }
    m_findTouch = SelectionBar::Button::None;
    m_findBar->hide(SelectionBar::Button::None, nowMs());
    logLine("find: ended, %s", why);
}

// Previous and Next take touches while the bar is up; a touch anywhere else is the page's.
bool Session::findTouch(const Touch& touch)
{
    if (!m_findBar || !m_find.active())
        return false;
    auto button = m_findBar->hit(touch.x, touch.y);
    switch (touch.phase) {
    case Touch::Phase::Began:
        if (button == SelectionBar::Button::None)
            return false;
        m_findTouch = button;
        m_findBar->setPressed(button);
        sound(Sound::TouchOn);
        return true;
    case Touch::Phase::Moved:
        if (m_findTouch == SelectionBar::Button::None)
            return false;
        m_findBar->setPressed(button == m_findTouch ? button : SelectionBar::Button::None);
        return true;
    case Touch::Phase::Ended: {
        if (m_findTouch == SelectionBar::Button::None)
            return false;
        auto pressed = std::exchange(m_findTouch, SelectionBar::Button::None);
        m_findBar->setPressed(SelectionBar::Button::None);
        if (button != pressed)
            return true;
        Page* page = pageById(m_findPage);
        if (!page) {
            endFind("the tab went");
            return true;
        }
        m_findBar->use(pressed);
        TabFind engine(*page->tab);
        bool forward = pressed == SelectionBar::Button::Search;
        bool moved = m_find.step(engine, forward, nowMs());
        findLabels();
        sound(Sound::Button);
        logLine("find: %s, %s of %u", forward ? "next" : "previous", moved ? m_find.label().c_str() : "no place", m_find.hits());
        return true;
    }
    case Touch::Phase::None:
        break;
    }
    return false;
}

void Session::rumble(RumbleKind kind)
{
    if (!m_rumbleGate.allow(m_extras.rumble, kind, nowMs(), m_mediaPlaying || m_player->isOpen()))
        return;
    auto pattern = rumblePattern(kind);
    VPADControlMotor(VPAD_CHAN_0, pattern.steps, pattern.length);
    logLine("rumble: %s", kind == RumbleKind::Error ? "error" : "press");
}

// Reads back each screen's last frame and hands its PNG to the SD writer, so the card's write never
// holds a thread of the browser's. A screen that can't be read, like the HOME menu has the display, says so.
void Session::takeScreenshots()
{
    std::string folder = std::string(kDataDir) + "/screenshots";
    mkdir(folder.c_str(), 0777);
    long long seconds = static_cast<long long>(time(nullptr));
    for (bool tv : { true, false }) {
        std::vector<uint32_t> pixels;
        int width = 0;
        if (!m_screen.readBack(tv, pixels, width) || width <= 0) {
            logLine("screenshot: the %s isn't readable now", tv ? "TV" : "GamePad");
            continue;
        }
        int height = static_cast<int>(pixels.size()) / width;
        std::string png = encodePng(pixels.data(), width, height);
        if (png.empty()) {
            logWarning("screenshot: the %s's %dx%d can't be a PNG", tv ? "TV" : "GamePad", width, height);
            continue;
        }
        std::string name = screenshotName(seconds, ++m_shots, tv);
        wiiu_writer_save((folder + "/" + name).c_str(), png.data(), png.size());
        logLine("screenshot: %s %dx%d, %u KB, screenshots/%s", tv ? "TV" : "GamePad", width, height, static_cast<unsigned>(png.size() / 1024), name.c_str());
    }
    sound(Sound::Button);
}

// WordSearch comes up over the top of the GamePad when a search is typed, with the engine in use and no
// suggestions yet.
void Session::openSearchBand()
{
    if (!m_extras.searchSuggest || !m_extras.liveTyping)
        return;
    if (!m_suggestFetcher) {
        Media::CurlFetcher::Options options;
        options.caFile = Biscotti::trustRootsFile();
        options.userAgent = Biscotti::defaultUserAgent();
        options.connectSeconds = 4;
        options.stallSeconds = 4;
        options.totalSeconds = 6;
        options.maxBody = 64 * 1024;
        auto curl = std::make_shared<Media::CurlFetcher>(options);
        m_suggestFetcher = std::make_unique<SuggestFetcher>([curl, options, proxies = m_fetchProxy, seen = 0u, stop = m_iconsStop](const std::string& url, std::string& body) mutable {
            followProxy(*curl, options, *proxies, seen);
            auto response = curl->get(url, *stop);
            if (response.status != 200 || !response.error.empty() || response.body.empty())
                return false;
            body.assign(response.body.begin(), response.body.end());
            return true;
        });
    }
    m_suggestPager.clear();
    m_suggestSchedule.reset();
    m_suggestHeld = { };
    m_suggestTouching = false;
    m_state.search = { };
    m_state.search.up = true;
    m_state.search.yahoo = m_settings.values().engine == SearchEngine::Yahoo;
    logLine("suggest: WordSearch up for %s", m_state.search.yahoo ? "Yahoo!" : "Google");
    redraw();
}

void Session::closeSearchBand(const char* why)
{
    if (!m_state.search.up)
        return;
    m_state.search = { };
    m_suggestPager.clear();
    m_suggestSchedule.reset();
    m_suggestHeld = { };
    m_suggestTouching = false;
    logLine("suggest: WordSearch down, %s", why);
    redraw();
}

// Copies the pager's page and arrows into what the shell draws.
void Session::updateSearchBand()
{
    auto& band = m_state.search;
    band.items = m_suggestPager.visible();
    band.prev = m_suggestPager.hasPrev();
    band.next = m_suggestPager.hasNext();
    band.pressed = m_suggestHeld.part == SuggestPart::Item && m_suggestTouching ? m_suggestHeld.slot : -1;
    redraw();
}

// Asks once the text has sat still, takes the answer when it's for what's in the box now, and takes the
// band down when the keys have gone. Only the count of suggestions is logged, since the text is the
// person's.
void Session::runSuggestions()
{
    if (!m_state.search.up)
        return;
    if (m_keyboard != Keyboard::Search) {
        closeSearchBand("the keyboard went");
        return;
    }
    uint64_t ask = 0;
    std::string text = m_suggestSchedule.due(nowMs(), ask);
    if (!text.empty() && m_suggestFetcher)
        m_suggestFetcher->ask(ask, m_state.search.yahoo, text);
    SuggestFetcher::Result result;
    if (m_suggestFetcher && m_suggestFetcher->take(result)) {
        if (!m_suggestSchedule.current(result.ask) || result.yahoo != m_state.search.yahoo)
            return;
        if (!result.ok) {
            logLine("suggest: no answer from %s", result.yahoo ? "Yahoo!" : "Google");
            m_suggestPager.clear();
            updateSearchBand();
            return;
        }
        m_suggestPager.set(parseSuggestions(result.yahoo, result.body, result.typed));
        logLine("suggest: %u suggestions from %s", static_cast<unsigned>(m_suggestPager.size()), result.yahoo ? "Yahoo!" : "Google");
        updateSearchBand();
    }
}

// A touch in WordSearch's band: pressed parts show, a tap that lets go on the part it began on does its
// job. The keys have the touch first; this is for what's above them. True while it holds the touch.
bool Session::suggestTouch()
{
    if (!m_state.search.up || m_keyboard != Keyboard::Search)
        return false;
    int x = 0;
    int y = 0;
    bool down = padTouch(x, y);
    if (down && !m_suggestTouching) {
        auto hit = m_suggestPager.hit(x, y);
        if (hit.part == SuggestPart::None)
            return false;
        m_suggestTouching = true;
        m_suggestHeld = hit;
        sound(Sound::Button);
        updateSearchBand();
        m_touching = false;
        m_ignoreTouchUntilUp = true;
        return true;
    }
    if (!m_suggestTouching)
        return false;
    if (down) {
        auto held = stillHeld(m_suggestHeld, m_suggestPager.hit(x, y));
        if (held != m_suggestHeld) {
            m_suggestHeld = held;
            updateSearchBand();
        }
        return true;
    }
    auto held = std::exchange(m_suggestHeld, SuggestHit { });
    m_suggestTouching = false;
    // Let go: the part the press is still on, none once the finger was dragged off it.
    switch (held.part) {
    case SuggestPart::Item:
        if (const std::string* item = m_suggestPager.at(held.slot)) {
            std::string chosen = *item;
            logLine("suggest: slot %d taken, %u bytes", held.slot, static_cast<unsigned>(chosen.size()));
            dropKeyboard("suggestion");
            closeSearchBand("a suggestion was taken");
            withEngine(true, [this, chosen] { load(current(), searchURL(chosen, m_settings.values().engine)); });
        }
        break;
    case SuggestPart::ArrowUp:
    case SuggestPart::ArrowDown:
        if (m_suggestPager.step(held.part == SuggestPart::ArrowUp ? -1 : 1))
            logLine("suggest: page %d of %d", m_suggestPager.page() + 1, m_suggestPager.pages());
        break;
    case SuggestPart::Switch: {
        bool yahoo = !m_state.search.yahoo;
        m_state.search.yahoo = yahoo;
        m_settings.values().engine = yahoo ? SearchEngine::Yahoo : SearchEngine::Google;
        m_state.settings.engine = m_settings.values().engine;
        bool saved = m_settings.save();
        logLine("suggest: engine switched to %s%s", yahoo ? "Yahoo!" : "Google", saved ? "" : ", settings.txt not written");
        m_suggestPager.clear();
        std::string again = m_suggestSchedule.text();
        m_suggestSchedule.reset();
        m_suggestSchedule.typed(again, nowMs() - kSuggestQuietMs);
        break;
    }
    case SuggestPart::Delete:
        m_screen.keyboardSelectAll();
        m_screen.keyboardPaste("");
        logLine("suggest: text cleared");
        break;
    case SuggestPart::None:
        break;
    }
    if (m_state.search.up)
        updateSearchBand();
    return true;
}

void Session::inlineEditTouch(VPADStatus&)
{
    auto& model = m_inlineEdit->model();
    if (!model.up())
        return;
    int x = 0;
    int y = 0;
    bool down = padTouch(x, y);
    auto under = down ? m_inlineEdit->hit(x, y) : InlineEdit::Button::None;
    auto before = model.pressed();
    model.touch(down, under, m_inlineEdit->copyValid(), m_inlineEdit->pasteValid(), nowMs(), m_livePushes);
    if (model.pressed() != before) {
        ++m_state.pageOverlay;
        redraw();
    }
}

// Copy keeps all of the field's text and selects it, so the label comes in; Paste puts what Copy
// kept at the end of the text, or in place of it while it's selected.
void Session::inlineEditChose(InlineEdit::Button button)
{
    if (button == InlineEdit::Button::Copy) {
        bool kept = m_clipboard.set(m_liveTyped);
        m_screen.keyboardSelectAll();
        sound(Sound::Copy);
        logLine("inline edit: Copy, %u bytes kept, the field's text selected", kept ? static_cast<unsigned>(m_clipboard.text().size()) : 0u);
        return;
    }
    m_screen.keyboardPaste(m_clipboard.text());
    sound(Sound::Button);
    logLine("inline edit: Paste, %u bytes", static_cast<unsigned>(m_clipboard.text().size()));
}

// Brings the strip in while the keys alone are up for a page field and out after, with the label
// while the field's text is selected.
void Session::runInlineEdit()
{
    if (!m_inlineEdit)
        return;
    bool selected = false;
    bool keysUp = m_screen.keyboardKeysUp(selected) && m_keyboard == Keyboard::Field;
    double now = nowMs();
    auto& model = m_inlineEdit->model();
    bool wasUp = model.up();
    bool wasSelected = model.selected();
    bool changed = model.update(keysUp, selected, now);
    InlineEdit::Button chose;
    switch (model.settle(now, m_livePushes, chose)) {
    case InlineEditModel::Settle::Chose:
        inlineEditChose(chose);
        changed = true;
        break;
    case InlineEditModel::Settle::Keys:
        logLine("keyboard: suggestion picked, the tap on the strip's buttons was the keys'");
        break;
    case InlineEditModel::Settle::None:
        break;
    }
    if (model.up() != wasUp)
        logLine("inline edit: strip %s", keysUp ? "in over the keys" : "out");
    if (model.selected() != wasSelected)
        logLine("inline edit: selection label %s", model.selected() ? "in" : "out");
    bool valid[2] = { !m_liveTyped.empty(), !m_clipboard.empty() };
    m_inlineEdit->setValid(valid[0], valid[1]);
    if (valid[0] != m_inlineValid[0] || valid[1] != m_inlineValid[1])
        changed = true;
    m_inlineValid[0] = valid[0];
    m_inlineValid[1] = valid[1];
    bool moving = m_inlineEdit->moving(now);
    if (changed || moving || m_inlineMoving) {
        ++m_state.pageOverlay;
        redraw();
    }
    m_inlineMoving = moving;
}

// Ends a find whose page went away, moved on or went under a screen, and draws the bar while it's up or moving.
void Session::runFind()
{
    if (!m_findBar)
        return;
    if (m_find.active()) {
        Page* page = pageById(m_findPage);
        if (page != &current())
            endFind("the tab changed");
        else if (page->address != m_findAddress || page->loads != m_findLoads)
            endFind("the page changed");
        else if (mode() != Mode::Page)
            endFind("a screen came up");
    }
    bool moving = m_findBar->moving(nowMs());
    if (moving || m_findMoving) {
        ++m_state.pageOverlay;
        redraw();
    }
    m_findMoving = moving;
}

Session::Page* Session::pageById(int id)
{
    for (auto& page : m_pages) {
        if (page->id == id && page->tab)
            return page.get();
    }
    return nullptr;
}

int Session::indexOf(const Page* page) const
{
    for (size_t index = 0; index < m_pages.size(); ++index) {
        if (m_pages[index].get() == page)
            return static_cast<int>(index);
    }
    return -1;
}

Session::Page& Session::openTab()
{
    auto page = std::make_unique<Page>();
    page->id = m_nextId++;
    Page& opened = *page;
    m_pages.push_back(std::move(page));
    // Every tab paints into the Screen's one buffer, which only the tab showing gets to do.
    opened.tab = std::make_unique<Biscotti::Tab>(m_width, m_height, viewClient(opened), tabClient(opened), m_screen.pagePixels(),
        m_screen.pageStride());
    opened.tab->setSpatialNavigation(true);
    opened.tab->view().setVideoMode(&opened.videoMode);
    if (m_pageZoom != 1)
        opened.tab->setZoom(m_pageZoom, 1);
    opened.pageZoom = m_pageZoom;
    if (m_extras.historyPages)
        opened.tab->setHistoryLength(m_extras.historyPages);
    if (!m_userAgentString.empty())
        opened.tab->view().setUserAgent(m_userAgentString);
    m_remotes.addView(opened.tab->view());
    // A new page starts out showing, and only one tab shows.
    if (m_pages.size() > 1)
        opened.tab->setVisible(false);
    logPage(opened, "opened, %d open, heap %.1f MiB", static_cast<int>(m_pages.size()), heapInUse());
    m_tabsClock.changed();
    redraw();
    return opened;
}

void Session::switchTab(int index)
{
    if (index < 0 || index >= static_cast<int>(m_pages.size()) || index == m_current)
        return;
    // A list or a field's keyboard belongs to the tab going away.
    if (!m_state.list.empty())
        chooseListItem(-1);
    if (m_keyboard == Keyboard::Field)
        dropKeyboard("tab");
    current().tab->setVisible(false);
    m_current = index;
    // Shown again, the page paints itself whole over what the last tab left in the buffer.
    current().tab->setVisible(true);
    logPage(current(), "showing");
    startFade("tab switch", browser_ui::Desk::Anim_In, -1);
    if (!current().waitingURL.empty())
        load(current(), std::exchange(current().waitingURL, std::string()));
    m_tabsClock.changed();
    redraw();
}

// askLeave is false when the page asked for it itself, with window.close().
void Session::closeTab(int index, bool askLeave)
{
    if (index < 0 || index >= static_cast<int>(m_pages.size()))
        return;
    auto what = tabClose(static_cast<int>(m_pages.size()), m_extras.loneTabX, isStartPage(m_pages[index]->address));
    if (what == TabClose::None)
        return;
    if (askLeave && what != TabClose::Stays && m_extras.leaveSite && !m_quitting && !m_pages[index]->tab->mayClose()) {
        logPage(*m_pages[index], "leave-site: the tab stays open");
        return;
    }
    // A list or the picture viewer that's up belongs to the tab going, as switchTab has it.
    if (what != TabClose::Stays && index == m_current) {
        if (!m_state.list.empty())
            chooseListItem(-1);
        if (m_viewer && m_viewer->isOpen())
            closeImageViewer("its tab closed");
    }
    if (what == TabClose::Stays) {
        m_state.tabStrip = false;
        m_stripCloseAt = 0;
        logPage(*m_pages[index], "X on the only tab, already at the start page");
        redraw();
        return;
    }
    if (what == TabClose::StartPage) {
        // The only tab stays open on the start page, with the strip put away.
        Page& page = *m_pages[index];
        if (m_keyboardPage == &page)
            dropKeyboard("tab");
        page.icon.reset();
        m_state.tabStrip = false;
        m_stripCloseAt = 0;
        logPage(page, "closed as the only tab, the start page");
        load(page, startPage());
        redraw();
        return;
    }
    Page* closing = m_pages[index].get();
    int id = closing->id;
    m_authFlows.erase(id);
    if (m_keyboardPage == closing)
        dropKeyboard("tab");
    if (m_tapOnField == closing)
        m_tapOnField = nullptr;
    if (index == m_current) {
        // The tab to its right comes up, or the one to its left for the last.
        m_current = index + 1 < static_cast<int>(m_pages.size()) ? index + 1 : index - 1;
        current().tab->setVisible(true);
        logPage(current(), "showing");
        if (!current().waitingURL.empty())
            load(current(), std::exchange(current().waitingURL, std::string()));
    }
    closing->tab.reset();
    m_release.pageClosed(id);
    m_pages.erase(m_pages.begin() + index);
    if (m_current > index)
        --m_current;
    logLine("tab %d: closed, %d open, heap %.1f MiB", id, static_cast<int>(m_pages.size()), heapInUse());
    m_tabsClock.changed();
    redraw();
}

void Session::startTabs()
{
    if (m_extras.cleanExit && !m_runMarked) {
        // Only once, a PIN that lifts the launch restriction comes back through here.
        m_runMarked = true;
        m_uncleanRun = beginRun(
            kDataDir, [](const std::string& path) { struct stat info; return !stat(path.c_str(), &info); },
            [](const std::string& path) { wiiu_writer_save(path.c_str(), "1\n", 2); });
        logLine(m_uncleanRun ? "run: marker found, the last run did not end cleanly" : "run: marker not found, the last run ended cleanly");
    } else if (!m_extras.cleanExit)
        logLine("run: no marker, BISCOTTI_WEB_CLEAN_EXIT=0");
    if (m_extras.restoreTabs)
        restoreTabs(m_uncleanRun);
    else {
        logLine("tabs: not restored, BISCOTTI_WEB_RESTORE_TABS=0");
        load(openTab(), startPage());
    }
}

// The console browser's question for a restricted function, here for the whole browser. Cancel and
// a PIN that fails three times turn it away.
void Session::launchGateAsk()
{
    askLater(stockText("ParentalLock_ValidParentalLock"), { stockText("Dialog_CancelBtn"), stockText("ParentalLock_UnlockBtn") },
        [this](int answer) {
            if (answer != 1) {
                logLine("parental: Cancel, closing");
                launchBlocked();
                return;
            }
            m_afterPin = [this] {
                logLine("parental: the PIN lifted the browser restriction");
                m_launchLocked = false;
                startTabs();
            };
            m_pin.arm();
            showKeyboard(Keyboard::Pin, "", stockText("Keyboard_PinCodeGuide"), true);
        });
}

void Session::launchBlocked()
{
    askLater(stockText("Epub_Dialog_BrowserRestricted"), { stockText("Dialog_Ok") }, [this](int) {
        logLine("close");
        SYSLaunchMenu();
    });
}

void Session::restoreTabs(bool unclean)
{
    // The page the PIN question stood on, if there is one, goes before the tabs that come back.
    for (auto& page : m_pages)
        page->tab.reset();
    m_pages.clear();
    m_current = 0;
    std::string path = userData() + "/tabs.txt";
    // A save that got cut off left tabs.txt.new.
    wiiu_recover_file(path.c_str());
    // Only the first 64 KiB is read.
    std::string text(64 * 1024, '\0');
    ssize_t got = Present::readFileUpTo(path, text.data(), text.size());
    text.resize(got > 0 ? static_cast<size_t>(got) : 0);
    SavedTabs saved;
    bool parsed = parseSavedTabs(text, saved);
    m_restoring = true;
    if (!parsed || saved.tabs.empty()) {
        logLine("tabs: %s, one tab on the start page, BISCOTTI_WEB_RESTORE_TABS=0 for no restore", text.empty() ? "no tabs.txt" : parsed ? "none saved" : "tabs.txt isn't readable");
        load(openTab(), startPage());
        m_restoring = false;
        return;
    }
    // Every tab is made, but only the one that was showing loads. The rest load when they first show.
    int waiting = 0;
    for (size_t index = 0; index < saved.tabs.size(); ++index) {
        Page& page = openTab();
        const SavedTab& tab = saved.tabs[index];
        if (tab.address.empty()) {
            load(page, startPage());
            continue;
        }
        page.address = tab.address;
        page.title = tab.title;
        if (static_cast<int>(index) == saved.current && !planRestore(unclean).currentOnStartPage)
            load(page, tab.address);
        else if (static_cast<int>(index) == saved.current) {
            // The page showing when the last run ended is the likeliest cause, so it isn't opened again.
            load(page, startPage());
            logLine("tabs: the last run did not end cleanly, tab %d opens on the start page and its page is dropped", static_cast<int>(index) + 1);
        } else {
            page.waitingURL = tab.address;
            ++waiting;
        }
    }
    if (saved.current > 0) {
        // The tab showing is the one that was, the others hidden as openTab left them.
        current().tab->setVisible(false);
        m_current = saved.current;
        current().tab->setVisible(true);
    }
    m_restoring = false;
    m_tabsClock.wrote(nowMs());
    if (unclean)
        logLine("tabs: unclean exit, the other %d tabs wait unloaded", waiting);
    logLine("tabs: restored %d from tabs.txt, tab %d showing, %d wait to load until shown", static_cast<int>(saved.tabs.size()), saved.current + 1, waiting);
    redraw();
}

void Session::saveTabs(bool now)
{
    if (!m_extras.restoreTabs || m_restoring || m_launchLocked || m_pages.empty())
        return;
    if (now ? !m_tabsClock.dirty : !m_tabsClock.due(nowMs(), 3000))
        return;
    SavedTabs saved;
    for (auto& page : m_pages) {
        std::string address = !page->waitingURL.empty() ? page->waitingURL : page->address;
        saved.tabs.push_back({ isStartPage(address) ? std::string() : address, page->title });
    }
    saved.current = m_current;
    int cut = 0;
    std::string contents = serializeSavedTabs(saved, &cut);
    if (cut)
        logLine("tabs: %d address(es) over %u bytes cut at the query", cut, static_cast<unsigned>(kSavedAddressMax));
    wiiu_writer_save((userData() + "/tabs.txt").c_str(), contents.data(), contents.size());
    m_tabsClock.wrote(nowMs());
    logLine("tabs: saved %d, tab %d showing", static_cast<int>(saved.tabs.size()), m_current + 1);
}

void Session::logPage(const Page& page, const char* fmt, ...)
{
    char buffer[480];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    logLine("tab %d: %s", page.id, buffer);
}

std::string Session::profiledAddress()
{
    Page* page = pageById(pageProfile.page);
    return page ? forLog(page->address) : std::string("a closed tab");
}

std::string Session::fromPage(const Page& page, const std::string& text)
{
    if (&page == &current())
        return text;
    std::string host = hostOf(page.address);
    return host.empty() ? ownText("Own_Dialog_AnotherTab", { text })
                        : ownText("Own_Dialog_AnotherTabHost", { host, text });
}

void Session::redraw()
{
    if (!m_shell)
        return;
    if (!m_pages.empty()) {
        auto& page = current();
        m_state.address = shownAddress(page.address);
        m_state.title = page.title;
        m_state.icon = page.icon;
        m_state.loading = page.loading;
        m_state.progress = page.progress;
        m_state.security = page.security;
        m_state.canGoBack = page.canGoBack;
        m_state.canGoForward = page.canGoForward;
        // The start page keeps both zoom buttons gray.
        bool start = isStartPage(page.address);
        m_state.canZoomOut = !start && zoomOf(page) > zoomLevels().front() * 1.001;
        m_state.canZoomIn = !start && zoomOf(page) < kZoomMax / 1.001;
        // A tab without a title yet goes by its host, or its address when that has none.
        m_state.tabs.clear();
        for (auto& each : m_pages) {
            std::string title = each->title;
            if (title.empty())
                title = hostOf(each->address);
            if (title.empty())
                title = firstCharacters(each->address, kAddressLength);
            m_state.tabs.push_back({ title, each->loading, each->progress, each->icon });
        }
        m_state.currentTab = m_current;
        m_state.canAddTab = m_pages.size() < kMaxTabs;
        m_state.canCloseLast = tabClose(1, m_extras.loneTabX, isStartPage(current().address)) != TabClose::None;
    }
    // The TV says what the GamePad has up, or with the player on it, the video's state.
    m_state.player = !m_player->isOpen() ? ShellState::Player::None : m_player->tvOnly() ? ShellState::Player::TvOnly : ShellState::Player::Both;
    // A dialog or a dropdown over the player says so first.
    if (m_player->isOpen() && m_state.dialog.empty() && m_state.list.empty()) {
        switch (m_videoControls->tvNotice(m_player->element())) {
        case Present::MediaControls::TvNotice::Paused:
            m_state.tvNotice = stockText("TvInfo_MediaPlayer_Pause");
            break;
        case Present::MediaControls::TvNotice::Finished:
            m_state.tvNotice = stockText("TvInfo_MediaPlayer_PlayCompleted");
            break;
        case Present::MediaControls::TvNotice::Error:
            m_state.tvNotice = stockText("TvInfo_Error");
            break;
        case Present::MediaControls::TvNotice::None:
            m_state.tvNotice.clear();
            break;
        }
    } else if (!m_keyboardNotice.empty())
        m_state.tvNotice = m_keyboardNotice;
    else if (m_state.dialogTitle == stockText("PageInfo_DialogTitle") && !m_state.dialog.empty())
        m_state.tvNotice = stockText("TvInfo_PageInfo");
    else if (!m_state.dialog.empty())
        m_state.tvNotice = stockText("TvInfo_Dialog");
    else if (!m_state.list.empty())
        m_state.tvNotice = stockText("TvInfo_DropDownList");
    else if (m_state.settings.page != SettingsPage::None)
        m_state.tvNotice = stockText("TvInfo_Config");
    else if (m_state.history.open)
        m_state.tvNotice = ownText("Own_TvInfo_History");
    else if (m_state.book.open && m_state.book.editing >= 0)
        m_state.tvNotice = stockText("TvInfo_BookmarkEdit");
    else if (m_state.book.open)
        m_state.tvNotice = stockText("TvInfo_Bookmark");
    else
        m_state.tvNotice.clear();
    // The first few draws' times, texture loads included, for the log.
    double start = nowMs();
    m_shell->draw(m_state, start);
    if (m_artLines < 8) {
        ++m_artLines;
        logLine("art: shell drawn in %.1f ms", nowMs() - start);
    }
}

} // namespace

void readEnvironment()
{
    wiiu_env_read((std::string(kDataDir) + "/env.txt").c_str());
    applyEnvDefaults(getenv, [](const char* name, const char* value) { setenv(name, value, 1); },
        [](const EnvDefault& entry, bool set) {
            if (set)
                logLine("env: %s=%s by default, %s=%s in env.txt changes it", entry.name, entry.value, entry.name, strcmp(entry.value, "0") ? "0" : "1");
            else
                logLine("env: %s as env.txt has it, not Biscotti Web's %s", entry.name, entry.value);
        });
}

void logLine(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    Biscotti::Log::vwrite(Biscotti::Log::Level::Info, fmt, args);
    va_end(args);
}

void logWarning(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    Biscotti::Log::vwrite(Biscotti::Log::Level::Warning, fmt, args);
    va_end(args);
}

void logError(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    Biscotti::Log::vwrite(Biscotti::Log::Level::Error, fmt, args);
    va_end(args);
}

Browser::Browser(Present::Screen& screen, Present::GamePadInput& input, ConsoleSettings console, std::string miiName)
    : m_screen(screen)
    , m_input(input)
    , m_console(std::move(console))
    , m_miiName(std::move(miiName))
{
}

Browser::~Browser()
{
    // A thread still running keeps its stack.
    if (stop())
        free(m_stack);
}

bool Browser::start()
{
    m_stack = memalign(16, kStackSize);
    if (!m_stack)
        return false;
    // A step under the main thread, which puts the frames up, as webtest's engine thread is: core 1
    // and 17 in the placement table's ENGINE row.
    int core = 1, priority = 17;
    wiiu_thread_place("ENGINE", &core, &priority);
    m_started = OSCreateThread(&m_thread, threadMain, 0, reinterpret_cast<char*>(this), static_cast<uint8_t*>(m_stack) + kStackSize,
        kStackSize, priority, static_cast<OSThreadAttributes>(wiiu_thread_affinity(core)));
    if (!m_started)
        return false;
    OSSetThreadName(&m_thread, "engine");
    OSResumeThread(&m_thread);
    return true;
}

bool Browser::stop()
{
    if (m_abandoned)
        return false;
    if (!m_started)
        return true;
    m_quitting = true;
    if (!Present::joinHolding(m_thread, kStopMs, Present::kExitHoldMs, "engine thread")) {
        m_abandoned = true;
        return false;
    }
    m_started = false;
    return true;
}

int Browser::threadMain(int, const char** argv)
{
    // argv is the Browser that start() handed OSCreateThread.
    auto* browser = static_cast<Browser*>(const_cast<void*>(static_cast<const void*>(argv)));
    Session session(browser->m_screen, browser->m_input, browser->m_quitting, browser->m_videoSource, std::move(browser->m_console), std::move(browser->m_miiName));
    session.run();
    if (!session.refusal().empty()) {
        browser->m_refusal = session.refusal();
        browser->m_refused = true;
    }
    finishPageProfile("the app's exit");
    return 0;
}

} // namespace BiscottiWeb
