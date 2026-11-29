// Poses the full-screen player's GamePad bar and spinner the way the app does, over a picture of the
// video, and writes each pose's quads to OUT/<name>.txt for test/tools/settings-render.py to draw.
//   media-render OUT [SPINNER_FRAME]
// Each pose's GamePad quads go in <name>.txt and the TV's, which hold only the spinner, in
// <name>-tv.txt. BISCOTTI_WEB_SPINNER_STOCK=0 poses the spinner the old way, at the layout's size
// with no pattern, and SPINNER_FRAME sets how far into its 60-frame turn the spinner is, 10 to
// start with.

#include "StockMessages.h"

#include "FullscreenPlayer.h"
#include "QuadDump.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace BiscottiWeb;

namespace {

Biscotti::MediaElement element(bool paused, bool loading)
{
    Biscotti::MediaElement media;
    media.id = 1;
    media.video = true;
    media.hasVideo = true;
    media.hasAudio = true;
    media.paused = paused;
    media.readyState = 4;
    // NETWORK_IDLE, so Play isn't drawn disabled.
    media.networkState = 1;
    media.duration = 60;
    media.currentTime = 24;
    media.bufferedEnd = 38;
    media.videoWidth = 1280;
    media.videoHeight = 720;
    if (loading) {
        media.readyState = 0;
        media.networkState = Present::MediaControls::kNetworkEmpty;
        media.duration = NAN;
        media.currentTime = 0;
        media.bufferedEnd = 0;
    }
    return media;
}

struct Pose {
    const char* name;
    bool paused;
    bool touch;
    bool knob;
    bool spinner;
    // Nothing is known about the stream yet.
    bool loading;
    // The settings button in the quality slot, lit when the menu has something, with two caption
    // tracks for CC, and the video on the TV alone with the bar at the top.
    bool menu { false };
    bool usable { false };
    bool top { false };
    // Two caption tracks with a cue showing, and the skip row shown over the bar.
    bool cue { false };
    // A Wii Remote's pointer over the play button.
    bool hover { false };
};

bool write(const std::string& dir, const Pose& pose, int spinnerFrame)
{
    FullscreenPlayer player;
    const char* stock = getenv("BISCOTTI_WEB_SPINNER_STOCK");
    player.setSpinnerStock(!stock || strcmp(stock, "0"));
    Biscotti::MediaElement media = element(pose.paused, pose.loading);
    if (pose.cue) {
        media.captionTracks = 2;
        media.captionTrack = 0;
        Biscotti::MediaCue cue;
        cue.text = "A caption on two lines,\nwhich stay clear of the bar and the buttons over it.";
        media.cues.push_back(cue);
    }
    if (pose.menu) {
        media.captionTracks = 2;
        media.captionTrack = 0;
    }
    player.open(media, pose.top, 0, true, pose.menu);
    player.setMenuUsable(pose.usable);
    if (pose.cue) {
        PlayerTransport::Shown shown;
        shown.button[static_cast<int>(PlayerTransport::Button::Back)] = true;
        shown.button[static_cast<int>(PlayerTransport::Button::Forward)] = true;
        player.setTransport(shown);
    }
    Present::MediaControls::Spinner spinner;
    if (pose.spinner) {
        spinner.phase = Present::MediaControls::Spinner::Phase::Loop;
        spinner.frame = spinnerFrame;
    }
    double now = 2;
    player.update(media, spinner, now);
    if (pose.touch) {
        // The play button's middle, then held a moment.
        player.touch(140, 456, now);
        now += 0.3;
        player.update(media, spinner, now);
    }
    if (pose.hover) {
        player.pointerMove(140 / 854.0, 456 / 480.0, now);
        now += 0.3;
        player.update(media, spinner, now);
    }
    if (pose.knob) {
        player.release(now);
        now += 0.5;
        player.touch(static_cast<int>(271 + 300 * media.currentTime / media.duration), 456, now);
        now += 0.3;
        player.update(media, spinner, now);
    }
    std::vector<Quad> quads;
    player.emit(true, quads, 1280, 720);
    size_t tvQuads = quads.size();
    player.emit(false, quads, 854, 480);
    std::printf("media-render: %s, %zu quads (%zu on the TV)\n", pose.name, quads.size(), tvQuads);
    std::vector<Quad> tv(quads.begin(), quads.begin() + static_cast<long>(tvQuads));
    quads.erase(quads.begin(), quads.begin() + static_cast<long>(tvQuads));
    return writeQuads(dir, std::string(pose.name) + "-tv.txt", tv) && writeQuads(dir, std::string(pose.name) + ".txt", quads);
}

} // namespace

int main(int argc, char** argv)
{
    if (!loadStockMessages())
        return 0;
    if (argc < 2) {
        std::fprintf(stderr, "usage: media-render OUT [SPINNER_FRAME]\n");
        return 1;
    }
    int spinnerFrame = argc > 2 ? atoi(argv[2]) : 10;
    const Pose poses[] = {
        { "playing", false, false, false, false, false },
        { "paused", true, false, false, false, false },
        { "play-pressed", true, true, false, false, false },
        { "knob-held", false, false, true, false, false },
        { "spinner", false, false, false, true, false },
        { "loading", true, false, false, true, true },
        { "settings", false, false, false, false, false, true, true },
        { "settings-dim", true, false, false, false, false, true, false },
        { "settings-top", false, false, false, false, false, true, true, true },
        { "captions", false, false, false, false, false, false, false, false, true },
        { "hover", true, false, false, false, false, false, false, false, false, true },
    };
    for (const Pose& pose : poses) {
        if (!write(argv[1], pose, spinnerFrame))
            return 1;
    }
    return 0;
}
