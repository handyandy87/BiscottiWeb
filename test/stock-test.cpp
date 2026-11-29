// Mac checks for Stock.cpp: button repeat timing, the list cap, the favorite bookmarks and the
// switches.

#include "../src/Stock.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

using namespace BiscottiWeb;

static int failures = 0;

#define CHECK(condition)                                                    \
    do {                                                                    \
        if (!(condition)) {                                                 \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            ++failures;                                                     \
        }                                                                   \
    } while (0)

static void repeatAtSixty()
{
    ButtonRepeat repeat;
    constexpr uint32_t kUp = 1;
    std::vector<int> fired;
    for (int frame = 0; frame < 31; ++frame) {
        if (repeat.step(kUp, 1))
            fired.push_back(frame);
    }
    // Down at 0, then 15 frames on, then every 5.
    CHECK((fired == std::vector<int> { 0, 15, 20, 25, 30 }));
    // Let go and pressed again starts over.
    CHECK(!repeat.step(0, 1));
    CHECK(repeat.step(kUp, 1) == kUp);
    CHECK(!repeat.step(kUp, 1));
}

static void repeatAtThirty()
{
    // The loop runs at about 30 a second, two frames a step.
    ButtonRepeat repeat;
    std::vector<int> fired;
    for (int step = 0; step < 16; ++step) {
        if (repeat.step(2, step ? 2 : 1))
            fired.push_back(step);
    }
    // Frames 0, then 15 at step 8 (frame 15), 20 at step 10, 25 at 12, 30 at 15.
    CHECK((fired == std::vector<int> { 0, 8, 10, 13, 15 }));
}

static void repeatOneAtATime()
{
    ButtonRepeat repeat;
    CHECK(repeat.step(1, 1) == 1);
    CHECK(repeat.step(1, 15) == 1);
    // A second button fires as it goes down and takes the repeat over.
    CHECK(repeat.step(3, 1) == 2);
    CHECK(repeat.step(3, 10) == 0);
    CHECK(repeat.step(3, 5) == 2);
    // Letting go of it leaves the first one held and quiet.
    CHECK(repeat.step(1, 30) == 0);
    CHECK(repeat.step(1, 30) == 0);
}

static void bookOpening()
{
    constexpr int64_t kWeek = 7 * 24 * 60 * 60;
    constexpr int64_t now = 1'800'000'000;
    CHECK(longOpening(0, now));
    CHECK(!longOpening(now - kWeek + 1, now));
    CHECK(longOpening(now - kWeek, now));
    CHECK(!longOpening(now + 3600, now));
}

static void listCap()
{
    CHECK(shownItems(10) == 10);
    CHECK(shownItems(500) == 500);
    CHECK(shownItems(501) == 500);
    CHECK(shownItems(2000) == 500);
}

static void favoriteList()
{
    constexpr int64_t kDay = 24 * 60 * 60;
    constexpr int64_t now = 1'800'000'000;
    CHECK(decayedScore(10, now - 6 * kDay, now) == 10);
    CHECK(decayedScore(10, now - 7 * kDay, now) == 10);
    CHECK(std::fabs(decayedScore(10, now - 60 * kDay, now) - 2) < 1e-9);
    CHECK(std::fabs(decayedScore(10, now - 400 * kDay, now) - 2) < 1e-9);
    double halfway = decayedScore(10, now - (7 * kDay + 53 * kDay / 2), now);
    CHECK(std::fabs(halfway - 9) < 1e-9);

    uint32_t score = 0;
    int64_t lastVisit = 0;
    visit(score, lastVisit, now);
    CHECK(score == 1 && lastVisit == now);
    visit(score, lastVisit, now);
    CHECK(score == 2);
    // Two months away brings 10 down to 2, and the visit makes it 3.
    score = 10;
    lastVisit = now - 60 * kDay;
    visit(score, lastVisit, now);
    CHECK(score == 3);

    std::vector<Favorite> book {
        { 0, "a", "http://a/", 3, now - kDay },
        { 1, "b", "http://b/", 0, 0 },
        { 2, "c", "http://c/", 7, now - kDay },
        { 5, "d", "http://d/", 3, now - 2 * kDay },
        { 6, "e", "http://e/", 0, 0 },
        { 9, "f", "http://f/", 20, now - 90 * kDay },
        { 12, "g", "http://g/", 9, now },
    };
    auto top = favorites(book, now);
    std::string order;
    for (auto& each : top)
        order += each.title;
    // f's 20 faded to 4. a and d tie on 3 and a went last. The never opened fill in, later slot first.
    CHECK(order == "gcfad");
    CHECK(favorites({ { 0, "a", "http://a/", 0, 0 }, { 3, "b", "http://b/", 0, 0 } }, now).front().title == "b");
    CHECK(favorites({ }, now).empty());
}

static void curtain()
{
    using A = CurtainButton::Action;
    CurtainButton button;
    // Open: the press closes it, and letting go of that press leaves it closed.
    CHECK(button.step(true, false, 1) == A::Close);
    CHECK(button.step(true, true, 1) == A::None);
    CHECK(button.step(false, true, 1) == A::None);
    // Closed: nothing on the press, and the release opens it.
    CHECK(button.step(true, true, 1) == A::None);
    CHECK(button.step(true, true, 5) == A::None);
    CHECK(button.step(false, true, 1) == A::Open);
    // Held 20 frames, the show starts on the 20th and the release is its hit.
    button.step(true, false, 1);
    button.step(false, true, 1);
    CHECK(button.step(true, true, 1) == A::None);
    for (int frame = 0; frame < 18; ++frame)
        CHECK(button.step(true, true, 1) == A::None);
    CHECK(button.heldFrames() == 18);
    CHECK(button.step(true, true, 1) == A::None);
    CHECK(button.step(true, true, 1) == A::ShowStart);
    // It starts once, however long X stays down.
    for (int frame = 0; frame < 600; ++frame)
        CHECK(button.step(true, true, 1) == A::None);
    CHECK(button.step(false, true, 1) == A::ShowHit);
    // Let go at 19 frames and it's a plain open.
    button.step(true, false, 1);
    button.step(false, true, 1);
    button.step(true, true, 1);
    for (int frame = 0; frame < 18; ++frame)
        button.step(true, true, 1);
    CHECK(button.step(false, true, 1) == A::Open);
    // At 30 steps a second, 10 steps of 2 frames.
    button.step(true, false, 2);
    button.step(false, true, 2);
    button.step(true, true, 2);
    for (int step = 0; step < 9; ++step)
        CHECK(button.step(true, true, 2) == A::None);
    CHECK(button.step(true, true, 2) == A::ShowStart);
    CHECK(button.step(false, true, 2) == A::ShowHit);
    // The press that closed the curtain never starts a show, however long it's held.
    button.step(true, false, 1);
    for (int frame = 0; frame < 60; ++frame)
        CHECK(button.step(true, true, 1) == A::None);
    CHECK(button.step(false, true, 1) == A::None);
    // With the show off a long hold opens on the release like a short one.
    button.step(true, true, 1);
    for (int frame = 0; frame < 60; ++frame)
        CHECK(button.step(true, true, 1, false) == A::None);
    CHECK(button.step(false, true, 1, false) == A::Open);
    // Cancelled, as with the HOME menu in the way: no hit, and the next press starts afresh.
    button.step(true, true, 1);
    for (int frame = 0; frame < 20; ++frame)
        button.step(true, true, 1);
    button.cancel();
    CHECK(button.step(false, true, 1) == A::None);
    CHECK(button.heldFrames() == 0);
    CHECK(button.step(true, true, 1) == A::None);
    CHECK(button.step(false, true, 1) == A::Open);
}

static void marks()
{
    using K = DropMark::Kind;
    // Off the spread showing, nothing.
    CHECK(dropMark(-1, false, 3, 0).kind == K::None);
    CHECK(dropMark(12, false, 3, 0).kind == K::None);
    // The carried one's own slot and an empty one get the frame.
    auto own = dropMark(3, false, 3, 0);
    CHECK(own.kind == K::Frame && own.slot == 3);
    auto empty = dropMark(14, true, 3, 1);
    CHECK(empty.kind == K::Frame && empty.slot == 14);
    // A taken slot gets the bar over it.
    auto over = dropMark(2, false, 7, 0);
    CHECK(over.kind == K::Bar && over.slot == 2 && !over.below);
    // From higher up on the spread, the gap after it, and after a page's last slot the bar goes
    // under it.
    auto after = dropMark(2, false, 0, 0);
    CHECK(after.kind == K::Bar && after.slot == 3 && !after.below);
    auto lastLeft = dropMark(4, false, 1, 0);
    CHECK(lastLeft.kind == K::Bar && lastLeft.slot == 4 && lastLeft.below);
    auto lastRight = dropMark(19, false, 12, 1);
    CHECK(lastRight.kind == K::Bar && lastRight.slot == 19 && lastRight.below);
    // From another spread, no shift.
    auto fromAway = dropMark(14, false, 2, 1);
    CHECK(fromAway.kind == K::Bar && fromAway.slot == 14 && !fromAway.below);
}

static void switches()
{
    setenv("BISCOTTI_WEB_REPEAT", "0", 1);
    setenv("BISCOTTI_WEB_HISTORY", "0", 1);
    unsetenv("BISCOTTI_WEB_FAVORITES");
    int lines = 0;
    auto read = readStockSwitches([&](const std::string&) { ++lines; });
    CHECK(!read.repeat);
    CHECK(read.favorites);
    CHECK(read.historyPages == 0);
    CHECK(lines == 103);
    CHECK(read.dragPage && read.suggestRoom);
    CHECK(read.drawCache);
    CHECK(read.topBarHit && read.padNav && read.settingsBack);
    CHECK(read.pageFade);
    CHECK(!read.addressKeys && read.languages);
    CHECK(read.loneTabX && read.windowClose && read.popupRules && read.leaveSite && read.iconReloadWait && read.liveTyping && read.keyboardOnly && read.keyboardScroll && read.sounds && read.soundTail && read.playerSounds && read.uiSoundsExtra && read.audioControls && read.inlineSpinner && read.captions && read.playerMenu);
    CHECK(read.miiMotion && read.httpErrors && read.formCursor && read.authDialog && read.infoDialogs && read.stockDialogs && read.ripples && read.loadingScreen && !read.waitingSound);
    CHECK(read.dropdown && read.holdMenu && read.imageViewer && read.imageDisplay);
    CHECK(read.focusFrame && read.linkShade && read.selectFrame && read.pageShadow && read.curtainShow && !read.tvCurtain && read.doubleTap && read.textSelect && read.restoreTabs && read.defaultBookmarks && read.holdB && read.parental && read.copyPaste && read.find && read.findHold && read.deleteStored && read.cleanExit && read.premultipliedIcons && read.inlineEdit);
    CHECK(!read.screenshot && !read.rumble && !read.searchSuggest && read.tiltScroll);
    setenv("BISCOTTI_WEB_RUMBLE", "1", 1);
    CHECK(readStockSwitches([](const std::string&) { }).rumble);
    unsetenv("BISCOTTI_WEB_RUMBLE");
    setenv("BISCOTTI_WEB_SCREENSHOT", "1", 1);
    CHECK(readStockSwitches([](const std::string&) { }).screenshot);
    unsetenv("BISCOTTI_WEB_SCREENSHOT");
    setenv("BISCOTTI_WEB_LINK_SHADE", "0", 1);
    setenv("BISCOTTI_WEB_SELECT_FRAME", "0", 1);
    auto framesOff = readStockSwitches([](const std::string&) { });
    CHECK(!framesOff.linkShade && !framesOff.selectFrame && framesOff.focusFrame);
    unsetenv("BISCOTTI_WEB_LINK_SHADE");
    CHECK(!readStockSwitches([](const std::string&) { }).tvCurtain);
    setenv("BISCOTTI_WEB_TV_CURTAIN", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).tvCurtain);
    setenv("BISCOTTI_WEB_TV_CURTAIN", "1", 1);
    CHECK(readStockSwitches([](const std::string&) { }).tvCurtain);
    unsetenv("BISCOTTI_WEB_TV_CURTAIN");
    unsetenv("BISCOTTI_WEB_SELECT_FRAME");
    setenv("BISCOTTI_WEB_FIND", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).find);
    unsetenv("BISCOTTI_WEB_FIND");
    setenv("BISCOTTI_WEB_FIND_HOLD", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).findHold);
    unsetenv("BISCOTTI_WEB_FIND_HOLD");
    setenv("BISCOTTI_WEB_DELETE_STORED", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).deleteStored);
    unsetenv("BISCOTTI_WEB_DELETE_STORED");
    CHECK(readStockSwitches([](const std::string&) { }).savedLogins);
    setenv("BISCOTTI_WEB_SAVED_LOGINS", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).savedLogins);
    unsetenv("BISCOTTI_WEB_SAVED_LOGINS");
    setenv("BISCOTTI_WEB_CLEAN_EXIT", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).cleanExit);
    unsetenv("BISCOTTI_WEB_CLEAN_EXIT");
    setenv("BISCOTTI_WEB_COPY_PASTE", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).copyPaste);
    unsetenv("BISCOTTI_WEB_COPY_PASTE");
    setenv("BISCOTTI_WEB_INLINE_EDIT", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).inlineEdit);
    unsetenv("BISCOTTI_WEB_INLINE_EDIT");
    setenv("BISCOTTI_WEB_PREMULTIPLIED", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).premultipliedIcons);
    unsetenv("BISCOTTI_WEB_PREMULTIPLIED");
    CHECK(readStockSwitches([](const std::string&) { }).cookieNotice);
    setenv("BISCOTTI_WEB_COOKIE_NOTICE", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).cookieNotice);
    unsetenv("BISCOTTI_WEB_COOKIE_NOTICE");
    setenv("BISCOTTI_WEB_PARENTAL", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).parental);
    unsetenv("BISCOTTI_WEB_PARENTAL");
    setenv("BISCOTTI_WEB_TILT_SCROLL", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).tiltScroll);
    unsetenv("BISCOTTI_WEB_TILT_SCROLL");
    CHECK(readStockSwitches([](const std::string&) { }).loupe);
    setenv("BISCOTTI_WEB_LOUPE", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).loupe);
    unsetenv("BISCOTTI_WEB_LOUPE");
    CHECK(readStockSwitches([](const std::string&) { }).controlRipples);
    setenv("BISCOTTI_WEB_CONTROL_RIPPLES", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).controlRipples);
    unsetenv("BISCOTTI_WEB_CONTROL_RIPPLES");
    CHECK(readStockSwitches([](const std::string&) { }).miiTips && readStockSwitches([](const std::string&) { }).manual);
    setenv("BISCOTTI_WEB_MII_TIPS", "0", 1);
    setenv("BISCOTTI_WEB_MANUAL", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).miiTips && !readStockSwitches([](const std::string&) { }).manual);
    CHECK(readStockSwitches([](const std::string&) { }).manualChrome);
    setenv("BISCOTTI_WEB_MANUAL_CHROME", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).manualChrome);
    unsetenv("BISCOTTI_WEB_MANUAL_CHROME");
    unsetenv("BISCOTTI_WEB_MII_TIPS");
    unsetenv("BISCOTTI_WEB_MANUAL");
    setenv("BISCOTTI_WEB_HOLD_B", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).holdB);
    unsetenv("BISCOTTI_WEB_HOLD_B");
    CHECK(readStockSwitches([](const std::string&) { }).localText);
    setenv("BISCOTTI_WEB_LOCAL_TEXT", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).localText);
    unsetenv("BISCOTTI_WEB_LOCAL_TEXT");
    CHECK(readStockSwitches([](const std::string&) { }).foregroundEvent);
    setenv("BISCOTTI_WEB_FOREGROUND_EVENT", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).foregroundEvent);
    unsetenv("BISCOTTI_WEB_FOREGROUND_EVENT");
    CHECK(!readStockSwitches([](const std::string&) { }).amiibo);
    setenv("BISCOTTI_WEB_AMIIBO", "1", 1);
    CHECK(readStockSwitches([](const std::string&) { }).amiibo);
    unsetenv("BISCOTTI_WEB_AMIIBO");
    CHECK(readStockSwitches([](const std::string&) { }).fatalDialog);
    setenv("BISCOTTI_WEB_FATAL_DIALOG", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).fatalDialog);
    unsetenv("BISCOTTI_WEB_FATAL_DIALOG");
    CHECK(readStockSwitches([](const std::string&) { }).homeNix);
    setenv("BISCOTTI_WEB_HOME_NIX", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).homeNix);
    unsetenv("BISCOTTI_WEB_HOME_NIX");
    CHECK(readStockSwitches([](const std::string&) { }).keyboardGuides);
    setenv("BISCOTTI_WEB_KEYBOARD_GUIDES", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).keyboardGuides);
    unsetenv("BISCOTTI_WEB_KEYBOARD_GUIDES");
    CHECK(readStockSwitches([](const std::string&) { }).apdNotice);
    setenv("BISCOTTI_WEB_APD_NOTICE", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).apdNotice);
    unsetenv("BISCOTTI_WEB_APD_NOTICE");
    CHECK(readStockSwitches([](const std::string&) { }).apdVideo);
    setenv("BISCOTTI_WEB_APD_VIDEO", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).apdVideo);
    unsetenv("BISCOTTI_WEB_APD_VIDEO");
    CHECK(readStockSwitches([](const std::string&) { }).playerShoulders);
    setenv("BISCOTTI_WEB_PLAYER_SHOULDERS", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).playerShoulders);
    unsetenv("BISCOTTI_WEB_PLAYER_SHOULDERS");
    CHECK(readStockSwitches([](const std::string&) { }).netNotice);
    setenv("BISCOTTI_WEB_NET_NOTICE", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).netNotice);
    unsetenv("BISCOTTI_WEB_NET_NOTICE");
    CHECK(readStockSwitches([](const std::string&) { }).stripHold);
    setenv("BISCOTTI_WEB_STRIP_HOLD", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).stripHold);
    unsetenv("BISCOTTI_WEB_STRIP_HOLD");
    setenv("BISCOTTI_WEB_DEFAULT_BOOKMARKS", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).defaultBookmarks);
    unsetenv("BISCOTTI_WEB_DEFAULT_BOOKMARKS");
    setenv("BISCOTTI_WEB_RESTORE_TABS", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).restoreTabs);
    unsetenv("BISCOTTI_WEB_RESTORE_TABS");
    setenv("BISCOTTI_WEB_DOUBLE_TAP", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).doubleTap);
    unsetenv("BISCOTTI_WEB_DOUBLE_TAP");
    setenv("BISCOTTI_WEB_HOLD_MENU", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).holdMenu);
    unsetenv("BISCOTTI_WEB_HOLD_MENU");
    setenv("BISCOTTI_WEB_AUTH_DIALOG", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).authDialog);
    unsetenv("BISCOTTI_WEB_AUTH_DIALOG");
    setenv("BISCOTTI_WEB_WAITING_SOUND", "1", 1);
    CHECK(readStockSwitches([](const std::string&) { }).waitingSound);
    setenv("BISCOTTI_WEB_WAITING_SOUND", "0", 1);
    CHECK(!readStockSwitches([](const std::string&) { }).waitingSound);
    unsetenv("BISCOTTI_WEB_WAITING_SOUND");
    unsetenv("BISCOTTI_WEB_REPEAT");
    unsetenv("BISCOTTI_WEB_HISTORY");
    CHECK(readStockSwitches([](const std::string&) { }).historyPages == 16);
}

void stickZoom()
{
    CHECK(stickZoomTarget(2, 0.667, 400, 854) == 0.667);
    CHECK(stickZoomTarget(0.667 * 1.01, 0.667, 0, 854) == 0.667 * 1.01);
    CHECK(stickZoomTarget(0.667, 0.667, 700, 854) == 854 / 700.0);
    CHECK(stickZoomTarget(0.667, 0.667, 200, 854) == 1.41391);
    CHECK(stickZoomTarget(0.667, 0.667, 2000, 854) == 0.667);
    CHECK(stickZoomTarget(1.3, 1.3, 200, 854) == 1.3);
}

int main()
{
    repeatAtSixty();
    repeatAtThirty();
    repeatOneAtATime();
    bookOpening();
    listCap();
    favoriteList();
    marks();
    curtain();
    stickZoom();
    switches();
    if (failures) {
        fprintf(stderr, "stock-test: %d failed\n", failures);
        return 1;
    }
    printf("stock-test: all passed\n");
    return 0;
}
