// Mac checks of PlayerPolicy.h: when a video opens the full-screen player.
#include "../src/PlayerPolicy.h"

#include <cstdio>

using namespace BiscottiWeb;

static int failures;

#define CHECK(condition)                                                          \
    do {                                                                          \
        if (!(condition)) {                                                       \
            std::printf("%s:%d: failed: %s\n", __FILE__, __LINE__, #condition);   \
            ++failures;                                                           \
        }                                                                         \
    } while (0)

int main()
{
    // BISCOTTI_WEB_VIDEO_INLINE: unset and anything but 0 is on.
    CHECK(PlayerPolicy::inlineFrom(nullptr));
    CHECK(PlayerPolicy::inlineFrom(""));
    CHECK(PlayerPolicy::inlineFrom("1"));
    CHECK(!PlayerPolicy::inlineFrom("0"));

    // Unset (the default): a play start stays in the page.
    PlayerPolicy policy;
    CHECK(policy.videoInline());
    CHECK(!policy.playStartOpens(true, false, false));
    CHECK(!policy.playStartOpens(true, true, false));
    CHECK(!policy.playStartOpens(false, false, false));
    // Unless the page has that video in fullscreen, and it has no playsinline.
    CHECK(policy.playStartOpens(true, false, true));
    CHECK(!policy.playStartOpens(true, true, true));
    CHECK(!policy.playStartOpens(false, false, true));

    // A page that puts a playing video without playsinline into fullscreen: once, on the pass it did.
    CHECK(!policy.fullscreenOpens(0, false, true));
    CHECK(policy.fullscreenOpens(7, false, true));
    CHECK(!policy.fullscreenOpens(7, false, true));
    CHECK(!policy.fullscreenOpens(0, false, true));
    CHECK(policy.fullscreenOpens(7, false, true));
    // A paused one, or one with playsinline, doesn't, and neither does it later when it plays.
    CHECK(!policy.fullscreenOpens(0, false, false));
    CHECK(!policy.fullscreenOpens(8, false, false));
    CHECK(!policy.fullscreenOpens(8, false, true));
    CHECK(!policy.fullscreenOpens(9, true, true));

    // BISCOTTI_WEB_VIDEO_INLINE=0: the console browser's rule, a play start of a video without playsinline.
    PlayerPolicy stock;
    stock.setInline(PlayerPolicy::inlineFrom("0"));
    CHECK(!stock.videoInline());
    CHECK(stock.playStartOpens(true, false, false));
    CHECK(stock.playStartOpens(true, false, true));
    CHECK(!stock.playStartOpens(true, true, false));
    CHECK(!stock.playStartOpens(true, true, true));
    CHECK(!stock.playStartOpens(false, false, false));
    CHECK(!stock.fullscreenOpens(7, false, true));

    // Page fullscreen: the player opens by default, only BISCOTTI_WEB_PAGE_FULLSCREEN=1 keeps it in the page.
    CHECK(!PlayerPolicy::pageFullscreenFrom(nullptr));
    CHECK(!PlayerPolicy::pageFullscreenFrom("0"));
    CHECK(!PlayerPolicy::pageFullscreenFrom(""));
    CHECK(PlayerPolicy::pageFullscreenFrom("1"));
    CHECK(!PlayerPolicy::keptInPage(PlayerPolicy::pageFullscreenFrom(nullptr), true, 0));
    CHECK(PlayerPolicy::keptInPage(PlayerPolicy::pageFullscreenFrom("1"), true, 0));
    CHECK(!PlayerPolicy::keptInPage(true, true, 2));
    CHECK(!PlayerPolicy::keptInPage(true, false, 0));
    // By default a playing video the page puts into fullscreen opens the player.
    PlayerPolicy byDefault;
    CHECK(byDefault.fullscreenOpens(5, false, true));

    // A video's area: shown, and at least 64 by 36.
    CHECK(PlayerPolicy::hasArea(true, 640, 360));
    CHECK(PlayerPolicy::hasArea(true, 64, 36));
    CHECK(!PlayerPolicy::hasArea(true, 63, 360));
    CHECK(!PlayerPolicy::hasArea(true, 640, 35));
    CHECK(!PlayerPolicy::hasArea(true, 0, 0));
    CHECK(!PlayerPolicy::hasArea(false, 640, 360));
    CHECK(PlayerPolicy::areaRuleFrom(nullptr));
    CHECK(PlayerPolicy::areaRuleFrom("1"));
    CHECK(!PlayerPolicy::areaRuleFrom("0"));

    // The choice at a play start, by default.
    using Choice = PlayerPolicy::Choice;
    PlayerPolicy area;
    PlayerPolicy::Start start;
    start.video = true;
    start.readyState = 4;
    start.hasVideo = true;
    // Embedded, with a visible area: stays, with or without playsinline.
    start.area = true;
    CHECK(area.choose(start) == Choice::Stay);
    start.playsInline = true;
    CHECK(area.choose(start) == Choice::Stay);
    start.playsInline = false;
    // Hidden, zero size, off screen or not attached all come as no area: opens.
    start.area = PlayerPolicy::hasArea(false, 640, 360);
    CHECK(area.choose(start) == Choice::Open);
    start.area = PlayerPolicy::hasArea(true, 0, 0);
    CHECK(area.choose(start) == Choice::Open);
    start.area = PlayerPolicy::hasArea(false, 0, 0);
    CHECK(area.choose(start) == Choice::Open);
    start.playsInline = true;
    CHECK(area.choose(start) == Choice::Open);
    start.playsInline = false;
    // Before its metadata: waits, then opens with a picture and stays without.
    start.readyState = 0;
    start.hasVideo = false;
    CHECK(area.choose(start) == Choice::Wait);
    start.readyState = 1;
    CHECK(area.choose(start) == Choice::Stay);
    start.hasVideo = true;
    CHECK(area.choose(start) == Choice::Open);
    // A media document fills the page, so it has an area and still opens, once it shows a picture.
    PlayerPolicy::Start document;
    document.video = true;
    document.mediaDocument = true;
    document.area = true;
    CHECK(area.choose(document) == Choice::Wait);
    document.readyState = 1;
    document.hasVideo = true;
    CHECK(area.choose(document) == Choice::Open);
    // An audio file as a media document, or a hidden <video> with only sound: stays.
    document.hasVideo = false;
    CHECK(area.choose(document) == Choice::Stay);
    // <audio> never opens it.
    PlayerPolicy::Start sound;
    CHECK(area.choose(sound) == Choice::Stay);
    // The page's fullscreen still opens it first, with an area and without playsinline.
    PlayerPolicy::Start full;
    full.video = true;
    full.area = true;
    full.pageFullscreen = true;
    CHECK(area.choose(full) == Choice::Open);
    // BISCOTTI_WEB_VIDEO_AREA=0 is the rule before this one.
    PlayerPolicy without;
    without.setAreaRule(PlayerPolicy::areaRuleFrom("0"));
    start.readyState = 4;
    start.hasVideo = true;
    start.area = false;
    CHECK(without.choose(start) == Choice::Stay);
    CHECK(without.choose(document) == Choice::Stay);
    CHECK(without.choose(full) == Choice::Open);
    // BISCOTTI_WEB_VIDEO_INLINE=0 opens a video without playsinline on any play start, and keeps playsinline.
    start.area = true;
    CHECK(stock.choose(start) == Choice::Open);
    start.playsInline = true;
    CHECK(stock.choose(start) == Choice::Stay);
    start.area = false;
    CHECK(stock.choose(start) == Choice::Stay);
    CHECK(stock.choose(sound) == Choice::Stay);

    // A video that had an area, was handed to the player and comes back: still has it, though the
    // engine now measures nothing (no renderer yet, a 0 by 0 box).
    PlayerPolicy back;
    PlayerPolicy::Measure inPage;
    inPage.shown = true;
    inPage.inViewport = true;
    inPage.rendered = true;
    inPage.width = 640;
    inPage.height = 360;
    CHECK(back.areaOf(292, inPage));
    CHECK(!back.fromPlayer(292));
    back.handedToPlayer(292, PlayerPolicy::hasArea(inPage.shown, inPage.width, inPage.height));
    CHECK(back.fromPlayer(292));
    PlayerPolicy::Measure gone;
    CHECK(back.areaOf(292, gone));
    CHECK(back.areaOf(292, inPage));
    // Another element, or one that is rendered and hidden or off screen, is judged by its own box.
    CHECK(!back.areaOf(293, gone));
    PlayerPolicy::Measure hidden = inPage;
    hidden.shown = false;
    CHECK(!back.areaOf(292, hidden));
    PlayerPolicy::Measure tiny = inPage;
    tiny.width = 20;
    tiny.height = 10;
    CHECK(!back.areaOf(292, tiny));
    // One handed over because it had no area keeps having none.
    back.handedToPlayer(601, false);
    CHECK(!back.areaOf(601, gone));
    CHECK(!back.areaOf(601, hidden));
    // A handed element's second trip replaces its first.
    back.handedToPlayer(601, true);
    CHECK(back.areaOf(601, gone));
    // A page loading forgets them.
    back.forgetPlayerElements();
    CHECK(!back.fromPlayer(292));
    CHECK(!back.areaOf(292, gone));

    // A video with no area before the layout settled is asked again, then decided.
    PlayerPolicy::Start unsettled;
    unsettled.video = true;
    unsettled.readyState = 4;
    unsettled.hasVideo = true;
    unsettled.settled = false;
    CHECK(area.choose(unsettled) == Choice::Wait);
    unsettled.settled = true;
    CHECK(area.choose(unsettled) == Choice::Open);
    unsettled.settled = false;
    unsettled.area = true;
    CHECK(area.choose(unsettled) == Choice::Stay);

    // A page's fullscreen request on the <video> itself opens the player, playing or not.
    PlayerPolicy request;
    CHECK(request.fullscreenOpens(21, false, false, true));
    CHECK(!request.fullscreenOpens(21, false, false, true));
    CHECK(!request.fullscreenOpens(0, false, false, true));
    CHECK(request.fullscreenOpens(21, false, true, true));
    CHECK(!request.fullscreenOpens(0, false, true, true));
    CHECK(request.fullscreenOpens(22, true, false, true));
    // A box around a video (a div, the page's own box) stays in the page while the video is paused,
    // and opens it for a playing one without playsinline.
    CHECK(!request.fullscreenOpens(0, false, false));
    CHECK(!request.fullscreenOpens(23, false, false, false));
    CHECK(!request.fullscreenOpens(0, false, false));
    CHECK(request.fullscreenOpens(24, false, true, false));
    // BISCOTTI_WEB_PAGE_FULLSCREEN=1 keeps the paused video in the page and leaves a playing one as it was.
    PlayerPolicy kept;
    kept.setPageFullscreen(true);
    CHECK(!kept.fullscreenOpens(21, false, false, true));
    CHECK(!kept.fullscreenOpens(0, false, false, true));
    CHECK(kept.fullscreenOpens(21, false, true, true));
    // BISCOTTI_WEB_VIDEO_INLINE=0 never opens it for a fullscreen request.
    CHECK(!stock.fullscreenOpens(31, false, false, true));

    if (failures) {
        std::printf("player-policy-test: %d failed\n", failures);
        return 1;
    }
    std::printf("player-policy-test: all passed\n");
    return 0;
}
