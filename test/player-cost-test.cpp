// What the full-screen player allocates in a frame where nothing changed, counted through a global
// operator new, and that the menu's yes-or-no question makes no list.
//   player-cost-test

#include "StockMessages.h"

#include "FullscreenPlayer.h"
#include "PlayerMenu.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <new>
#include <string>

namespace {

size_t g_allocations = 0;
bool g_counting = false;

int g_failures = 0;

void check(bool ok, const char* what)
{
    if (!ok) {
        std::printf("player-cost-test: FAIL %s\n", what);
        ++g_failures;
    }
}

} // namespace

void* operator new(size_t size)
{
    if (g_counting)
        ++g_allocations;
    if (void* memory = std::malloc(size ? size : 1))
        return memory;
    throw std::bad_alloc();
}

void operator delete(void* memory) noexcept { std::free(memory); }
void operator delete(void* memory, size_t) noexcept { std::free(memory); }

namespace {

Biscotti::MediaElement heavy()
{
    Biscotti::MediaElement media;
    media.id = 7;
    media.video = true;
    media.hasVideo = true;
    media.hasAudio = true;
    media.paused = false;
    media.readyState = 4;
    media.duration = 3725;
    media.currentTime = 1200;
    media.bufferedEnd = 1500;
    media.videoWidth = 1920;
    media.videoHeight = 1080;
    media.maxRate = 2;
    media.captionTracks = 3;
    media.captionTrack = 0;
    media.playlist = std::string(80, 'p');
    for (int index = 0; index < 8; ++index) {
        Biscotti::MediaQuality quality;
        quality.name = std::string(40, 'q');
        media.qualities.push_back(quality);
        Biscotti::MediaTrack track;
        track.label = std::string(40, 't');
        track.language = "en";
        media.captionInfo.push_back(track);
        media.audioInfo.push_back(track);
    }
    for (int index = 0; index < 30; ++index) {
        Biscotti::MediaCue cue;
        cue.text = std::string(120, 'c');
        cue.startTime = 1199;
        media.cues.push_back(cue);
    }
    return media;
}

void menuQuestion()
{
    using namespace BiscottiWeb;
    Biscotti::MediaElement media = heavy();
    g_allocations = 0;
    g_counting = true;
    bool yes = PlayerMenu::hasRows(media);
    g_counting = false;
    check(yes, "hasRows is true for an element with rows");
    check(g_allocations == 0, "hasRows allocates nothing");

    for (int variant = 0; variant < 64; ++variant) {
        Biscotti::MediaElement each;
        each.video = variant & 1;
        each.captionTracks = (variant & 2) ? 1 : 0;
        if (variant & 4)
            each.audioInfo.resize(2);
        if (variant & 8)
            each.qualities.resize(2);
        each.maxRate = (variant & 16) ? 2 : 1;
        each.duration = (variant & 32) ? 60 : INFINITY;
        check(PlayerMenu::hasRows(each) == !PlayerMenu::rows(each).empty(), "hasRows agrees with rows");
    }
    for (double rate : { 0.0, 0.5, 0.74, 0.75, 1.0, 2.0 })
        check(PlayerMenu::offersSpeeds(rate) == (PlayerMenu::speeds(rate).size() > 1), "offersSpeeds agrees with speeds");
}

void settledFrames()
{
    using namespace BiscottiWeb;
    FullscreenPlayer player;
    Biscotti::MediaElement media = heavy();
    player.open(media, false, 0, true, true);
    Present::MediaControls::Spinner spinner;
    double now = 0;
    for (int frame = 0; frame < 600; ++frame) {
        now += 1.0 / 60;
        player.setMenuUsable(PlayerMenu::hasRows(media));
        player.update(media, spinner, now);
    }
    unsigned poses = player.barPoses();
    g_allocations = 0;
    g_counting = true;
    bool changed = false;
    for (int frame = 0; frame < 60; ++frame) {
        now += 1.0 / 60;
        player.setMenuUsable(PlayerMenu::hasRows(media));
        changed = player.update(media, spinner, now) || changed;
    }
    g_counting = false;
    std::printf("player-cost-test: 60 settled frames, %zu allocations, %u bar poses\n", g_allocations, player.barPoses() - poses);
    check(!changed, "a settled player reports no change");
    check(g_allocations == 0, "a settled frame allocates nothing");
    check(player.barPoses() == poses, "a settled frame poses nothing");

    media.currentTime += 1;
    unsigned before = player.barPoses();
    now += 1.0 / 60;
    player.update(media, spinner, now);
    check(player.barPoses() == before + 1, "a changed time poses the bar");
}

} // namespace

int main()
{
    if (!loadStockMessages())
        return 0;
    menuQuestion();
    settledFrames();
    if (!g_failures)
        std::printf("player-cost-test: ok\n");
    return g_failures ? 1 : 0;
}
