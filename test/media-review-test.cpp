// Source checks for Browser.cpp, FullscreenPlayer.cpp and BiscottiMedia.cpp, which link the
// console's libraries and so can't run here: what the player's functions reset, where the speed
// list reads its rate, what a refused download logs and how the open line shows an address. Run
// from wiiu/BiscottiWeb/.
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>

static int failures = 0;

#define CHECK(condition) \
    do { \
        if (!(condition)) { \
            std::printf("  FAIL %s (line %d)\n", #condition, __LINE__); \
            ++failures; \
        } \
    } while (0)

static std::string read(const char* path)
{
    std::ifstream file(path);
    std::stringstream out;
    out << file.rdbuf();
    return out.str();
}

// The text of the function whose definition starts with head, up to its closing brace at column 0.
static std::string body(const std::string& source, const std::string& head)
{
    size_t start = source.find(head);
    if (start == std::string::npos)
        return "";
    size_t end = source.find("\n}\n", start);
    return end == std::string::npos ? "" : source.substr(start, end - start);
}

int main(int argc, char** argv)
{
    std::string browser = read("src/Browser.cpp");
    std::string player = read("src/FullscreenPlayer.cpp");
    CHECK(!browser.empty() && !player.empty());

    // A Scene made before its layout is read has room for no panes, so drawing it crashes. The two
    // that Session owns from the start wait for fillLayoutSlots.
    size_t filled = browser.find("fillLayoutSlots(");
    size_t controlsMade = browser.find("m_videoControls = std::make_unique<VideoControls>();");
    size_t playerMade = browser.find("m_player = std::make_unique<FullscreenPlayer>();");
    CHECK(filled != std::string::npos && controlsMade != std::string::npos && controlsMade > filled);
    CHECK(playerMade != std::string::npos && playerMade > filled);
    CHECK(browser.find("    VideoControls m_videoControls;") == std::string::npos);
    CHECK(browser.find("    FullscreenPlayer m_player;") == std::string::npos);

    // The speed row reads the element's own playbackRate, so a page that changes it shows, and a
    // rate of 0 reads Paused. A pick is read against the list as it showed, and logged with its label.
    CHECK(browser.find("m_playerRates") == std::string::npos);
    auto menu = body(browser, "void Session::openPlayerMenu(");
    CHECK(menu.find("auto rate = element.rate;") != std::string::npos);
    CHECK(menu.find("shown = element, labels = list.labels") != std::string::npos);
    CHECK(menu.find("PlayerMenu::answer(which, shown,") != std::string::npos);

    // A scrub the player closed in the middle of doesn't carry into the next one.
    auto close = body(browser, "void Session::closePlayer(");
    CHECK(close.find("m_playerScrubbing = false;") != std::string::npos);

    // With the player off nothing else reads the play starts.
    size_t on = browser.find("    if (m_playerOn)\n        runPlayer(page, elements);\n    else {");
    CHECK(on != std::string::npos && browser.substr(on, 300).find("m_videoControls->takePlayStarts();") != std::string::npos);

    // CC's track memory belongs to one video, and picking one with no tracks can't ask clamp for a
    // range that ends below its start.
    auto open = body(player, "void FullscreenPlayer::open(");
    CHECK(open.find("m_lastTrack = 0;") != std::string::npos);
    auto toggle = body(player, "void FullscreenPlayer::toggleCaptions(");
    CHECK(toggle.find("std::max(0, m_toolbar.element().captionTracks - 1)") != std::string::npos);

    // The player and the commands it sends run after the page lock is released, not under it.
    auto paint = body(browser, "void Session::paint(");
    size_t locked = paint.find("collectVideoControls(work);");
    size_t freed = paint.find("m_screen.unlockPage(");
    size_t answered = paint.find("answerVideoControls(work);");
    CHECK(locked != std::string::npos && freed != std::string::npos && answered != std::string::npos);
    CHECK(locked < freed && freed < answered);
    CHECK(body(browser, "void Session::collectVideoControls(").find("runPlayer(") == std::string::npos);

    // The console stays up for a video in the page as well as in the player.
    auto power = body(browser, "void Session::runPower(");
    CHECK(power.find("ApdVideoKeeper::holds(m_videoPlaying, m_mediaPlaying)") != std::string::npos);

    // A wiiu.videoplayer call with no player opened for it is dropped, not kept for the next one.
    auto run = body(browser, "void Session::runPlayer(");
    CHECK(run.find("if (called && !opening) {") != std::string::npos && run.find("page.videoMode.dropUnserved();") != std::string::npos);

    // A Wii Remote click that wakes the bar only wakes it.
    auto click = body(player, "void FullscreenPlayer::pointerClick(");
    CHECK(click.find("bool woke = m_toolbar.wake(now);") != std::string::npos && click.find("if (woke)\n        return;") != std::string::npos);

    // A touch on CC or a skip button never reaches the toolbar, so each wakes it itself.
    auto down = body(player, "void FullscreenPlayer::touch(");
    CHECK(down.find("if (m_touchOnCc || m_touchOnTransport >= 0)\n            m_toolbar.wake(now);") != std::string::npos);
    auto lift = body(player, "void FullscreenPlayer::release(");
    CHECK(lift.find("m_toolbar.wake(now);") != std::string::npos);

    // A dialog or a dropdown over the player is what the TV says, ahead of the video's state.
    CHECK(browser.find("if (m_player->isOpen() && m_state.dialog.empty() && m_state.list.empty()) {") != std::string::npos);

    // The inline bar lays out with its settings button, so the gear has a place to draw.
    auto inlineBar = body(read("src/VideoControls.cpp"), "void VideoControls::render(");
    CHECK(inlineBar.find("entry.controls.captionsButton(),\n        entry.controls.menuButton());") != std::string::npos);

    // CC and Y go through the helper the lists use, and ZL and ZR don't also reach the page.
    CHECK(run.find("keepCaptionsPick(hostOf(page.address), *element,") != std::string::npos);
    auto input = body(browser, "void Session::playerInput(");
    CHECK(input.find("m_player->takesZl() ? VPAD_BUTTON_ZL") != std::string::npos && input.find("m_player->takesZr() ? VPAD_BUTTON_ZR") != std::string::npos);

    // A refused download or upload says so in the log, with the address cut.
    CHECK(browser.find("logPage(*p, \"download refused: %s (%s)\", forLog(url).c_str(), ") != std::string::npos);
    CHECK(browser.find("logPage(*p, \"file chooser refused, no uploads, takes %s\"") != std::string::npos);

    // The engine's open line gets the address cut, since a media address can carry an API key.
    std::string engine = argc > 1 ? argv[1] : "../../webkit";
    std::string media = read((engine + "/media/BiscottiMedia.cpp").c_str());
    auto opened = media.find("BiscottiMedia: opened %s");
    CHECK(opened != std::string::npos);
    CHECK(media.find("#include \"UrlLog.h\"") < opened);
    CHECK(media.substr(opened, 120).find("::Media::urlForLog(m->url)") != std::string::npos);

    if (failures) {
        std::printf("media-review-test: %d failed\n", failures);
        return 1;
    }
    std::printf("media-review-test: all passed\n");
    return 0;
}
