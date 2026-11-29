// Poses the Settings page the way the app does and writes its quads to OUT/quads.txt, one line
// each, for test/tools/settings-render.py to draw. Text images go beside it as raw RGBA.
//   settings-render OUT [unset|google|yahoo] [scroll] [proxy] [version] [press] [frames]
// EXIT_FRAME=n draws the page n frames into its way out, after a close. The way out also runs its timing
// checks on every run (leaving, idle after, input not held, reopening, motion off).
// press names a button held down (thumb, cookies, help, back, confirm), and frames, when given, lets it go
// and shows that many frames into the Unselect.

#include "StockMessages.h"

#include <algorithm>
#include "QuadDump.h"
#include "SettingsScreen.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace BiscottiWeb;

static int exitFailures = 0;

#define EXIT_CHECK(x) \
    do { \
        if (!(x)) { \
            fprintf(stderr, "settings-render: exit check failed: %s (line %d)\n", #x, __LINE__); \
            ++exitFailures; \
        } \
    } while (0)

// A close keeps the page drawing for the Out animations' 20 frames, holds no touch while it does, goes
// idle after, starts the way in over when the page opens again, and doesn't play at all with the motion off.
static void checkExit(const SettingsView& open)
{
    constexpr double kFrame = 1000.0 / 60;
    SettingsView closed;
    std::vector<Quad> quads;
    SettingsScreen screen;
    screen.pose(open, 0);
    screen.pose(open, 10000);
    EXIT_CHECK(!screen.animating() && !screen.leaving());
    screen.pose(closed, 20000);
    EXIT_CHECK(screen.animating() && screen.leaving());
    screen.emit(quads);
    EXIT_CHECK(!quads.empty());
    EXIT_CHECK(screen.hit(400, 300) == SettingsItem::None);
    screen.pose(closed, 20000 + 10 * kFrame);
    EXIT_CHECK(screen.animating() && screen.leaving());
    screen.pose(closed, 20000 + 19 * kFrame);
    EXIT_CHECK(screen.animating() && screen.leaving());
    screen.pose(closed, 20000 + 20 * kFrame);
    EXIT_CHECK(!screen.animating() && !screen.leaving());
    quads.clear();
    screen.emit(quads);
    EXIT_CHECK(quads.empty());
    // Opened again partway through the Out: the way in starts over from its first frame.
    screen.pose(open, 30000);
    screen.pose(closed, 30100);
    EXIT_CHECK(screen.leaving());
    screen.pose(open, 30100 + 5 * kFrame);
    EXIT_CHECK(!screen.leaving() && screen.animating());
    screen.pose(open, 30100 + 26 * kFrame);
    EXIT_CHECK(!screen.animating());
    // With the motion off the close is as it was: nothing left to draw.
    SettingsScreen still;
    still.setStateMotion(false);
    still.pose(open, 0);
    still.pose(open, 10000);
    still.pose(closed, 20000);
    EXIT_CHECK(!still.animating() && !still.leaving());
    quads.clear();
    still.emit(quads);
    EXIT_CHECK(quads.empty());
}

// Picking an engine plays its check's 8 frames and then idles. Opening with one picked, or the motion off, plays nothing.
static void checkCheckOn(const SettingsView& open)
{
    constexpr double kFrame = 1000.0 / 60;
    SettingsView unset = open;
    unset.engine = SearchEngine::Unset;
    SettingsView google = open;
    google.engine = SearchEngine::Google;
    SettingsScreen screen;
    screen.pose(unset, 0);
    screen.pose(unset, 10000);
    EXIT_CHECK(!screen.animating());
    screen.pose(google, 20000);
    EXIT_CHECK(screen.animating());
    screen.pose(google, 20000 + 7 * kFrame);
    EXIT_CHECK(screen.animating());
    screen.pose(google, 20000 + 8 * kFrame);
    EXIT_CHECK(!screen.animating());
    // Picked again after Yahoo: Google's check starts over.
    SettingsView yahoo = open;
    yahoo.engine = SearchEngine::Yahoo;
    screen.pose(yahoo, 30000);
    screen.pose(google, 30100);
    EXIT_CHECK(screen.animating());
    SettingsScreen opened;
    opened.pose(google, 0);
    opened.pose(google, 10000);
    EXIT_CHECK(!opened.animating());
    SettingsScreen still;
    still.setStateMotion(false);
    still.pose(unset, 0);
    still.pose(unset, 10000);
    still.pose(google, 20000);
    EXIT_CHECK(!still.animating());
}

int main(int argc, char** argv)
{
    if (!loadStockMessages())
        return 0;
    if (argc < 2) {
        fprintf(stderr, "usage: settings-render OUT [unset|google|yahoo] [scroll] [proxy] [version]\n");
        return 1;
    }
    std::string dir = argv[1];
    SettingsView view;
    view.page = argc > 4 && !strcmp(argv[4], "proxy") ? SettingsPage::Proxy
        : argc > 4 && !strncmp(argv[4], "passwords", 9) ? SettingsPage::Passwords
                                                         : SettingsPage::Main;
    view.loginsOn = true;
    // passwords-off draws the logins page with its check cleared.
    view.saveLogins = !(argc > 4 && !strcmp(argv[4], "passwords-off"));
    view.version = argc > 5 ? argv[5] : "0.1";
    if (argc > 2 && !strcmp(argv[2], "google"))
        view.engine = SearchEngine::Google;
    else if (argc > 2 && !strcmp(argv[2], "yahoo"))
        view.engine = SearchEngine::Yahoo;
    view.scroll = argc > 3 ? static_cast<float>(atof(argv[3])) : 0;
    // BLOCK_ADS=on draws Block Ads checked with a count, nolist grayed with no list, and anything
    // else unchecked.
    // BLOCK_ADS=on|both|long|nolist|downloading, TRACKERS=on. both is the longest English status line, two lists;
    // long is twice that, for a language that runs longer.
    const char* blockAds = getenv("BLOCK_ADS");
    const char* trackers = getenv("TRACKERS");
    bool both = blockAds && !strcmp(blockAds, "both");
    bool longNote = blockAds && !strcmp(blockAds, "long");
    view.blockAds = blockAds && (!strcmp(blockAds, "on") || both || longNote || !strcmp(blockAds, "downloading"));
    view.blockAdsUsable = true;
    bool downloading = blockAds && !strcmp(blockAds, "downloading");
    view.blockAdsNote = blockAds && !strcmp(blockAds, "nolist") ? "No list yet"
        : downloading                                         ? "Downloading EasyList, 1.2 of 2.1 MB"
        : both                                                ? "Lists: EasyList and EasyPrivacy, updated Oct 6, 78,123 rules"
        : longNote ? "Lists: EasyList and EasyPrivacy, updated Oct 6, 78,123 rules. Lists: EasyList and EasyPrivacy, updated Oct 6, 78,123 rules"
        : view.blockAds                                       ? "List: EasyList, updated Oct 6, 54,977 rules"
                                                              : "Off";
    view.updateListUsable = view.blockAds && !downloading;
    view.blockTrackers = trackers && !strcmp(trackers, "on");
    view.blockTrackersUsable = view.blockAds;

    SettingsItem press = SettingsItem::None;
    if (argc > 6) {
        press = !strcmp(argv[6], "thumb") ? SettingsItem::ScrollBar : !strcmp(argv[6], "cookies") ? SettingsItem::Cookies
            : !strcmp(argv[6], "help") ? SettingsItem::HelpCookies : !strcmp(argv[6], "back") ? SettingsItem::Back
            : !strcmp(argv[6], "confirm") ? SettingsItem::Confirm : !strcmp(argv[6], "delete") ? SettingsItem::DeleteLogins
            : !strcmp(argv[6], "save") ? SettingsItem::SaveLogins : !strcmp(argv[6], "adblock") ? SettingsItem::BlockAds
                                                  : SettingsItem::None;
    }

    SettingsScreen screen;
    // The second pose is past the way in. A button held is posed a few frames after it went down.
    screen.pose(view, 0);
    screen.pose(view, 10000);
    if (press != SettingsItem::None) {
        view.pressed = press;
        screen.pose(view, 10000);
        screen.pose(view, 10100);
        if (argc > 7) {
            view.pressed = SettingsItem::None;
            screen.pose(view, 10100);
            screen.pose(view, 10100 + atof(argv[7]) * 1000 / 60);
        }
    }
    checkExit(view);
    checkCheckOn(view);
    // CHECK_FRAME draws the page that many frames after the engine was picked.
    if (const char* checkFrame = getenv("CHECK_FRAME")) {
        SettingsView before = view;
        before.engine = SearchEngine::Unset;
        screen.pose(before, 40000);
        screen.pose(view, 40100);
        screen.pose(view, 40100 + atof(checkFrame) * 1000 / 60);
    }
    // EXIT_FRAME draws the page after a close, that many frames into the Out.
    if (const char* exitFrame = getenv("EXIT_FRAME")) {
        SettingsView closed;
        screen.pose(view, 30000);
        screen.pose(closed, 30000);
        screen.pose(closed, 30000 + atof(exitFrame) * 1000 / 60);
    }
    std::vector<Quad> quads;
    screen.emit(quads);

    // On the main page, touches meet Developer Tools, then the Ad Blocking group's rows in their
    // order, then Version Information's help, scrolling down the column.
    if (view.page == SettingsPage::Main) {
        SettingsItem order[] = { SettingsItem::DeveloperTools, SettingsItem::BlockAds, SettingsItem::UpdateAdList, SettingsItem::BlockTrackers,
            SettingsItem::HelpVersion };
        float firstY[5] = { -1, -1, -1, -1, -1 };
        SettingsView scan = view;
        scan.pressed = SettingsItem::None;
        for (float scroll = 0; scroll <= screen.maxScroll() + 200; scroll += 200) {
            scan.scroll = std::min(scroll, screen.maxScroll());
            screen.pose(scan, 20000);
            for (int y = 60; y < 420; y += 2) {
                for (int x = 150; x < 720; x += 6) {
                    SettingsItem item = screen.hit(x, y);
                    for (int at = 0; at < 5; ++at) {
                        if (item == order[at] && firstY[at] < 0)
                            firstY[at] = y + scan.scroll;
                    }
                }
            }
        }
        for (int at = 0; at < 5; ++at) {
            if (firstY[at] < 0 || (at && firstY[at] <= firstY[at - 1])) {
                fprintf(stderr, "settings-render: the Ad Blocking group's rows are out of order at %d (%.0f)\n", at, firstY[at]);
                return 1;
            }
        }
        printf("settings-render: touch order Developer Tools %.0f, Block Ads %.0f, Update List %.0f, Also Block Trackers %.0f, Version help %.0f\n",
            firstY[0], firstY[1], firstY[2], firstY[3], firstY[4]);
    }

    if (exitFailures)
        return 1;
    if (!dumpQuads(dir, quads))
        return 1;
    printf("settings-render: %zu quads in %s/quads.txt\n", quads.size(), dir.c_str());
    return 0;
}
