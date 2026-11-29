// The console browser's inline controls over each <video controls> in the page, with the pictures
// from its Skin.dat, the player's speaker over a video with sound and no picture, and
// CanvasMpInline's pause mark over a video the full-screen player paused on its way back, and
// LoadingIcon over a video that waits for data.
// Present::MediaControls says when each part shows and what a press does. This draws them on both
// screens at the page's zoom and takes GamePad touches on them, on the thread that drives the page.

#pragma once

#include "CaptionOverlay.h"
#include "MediaControls.h"
#include "NativeAssets.h"
#include "Scene.h"
#include "Screen.h"
#include "BiscottiBrowsing.h"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace BiscottiWeb {

class ScreenLayer;

class VideoControls {
public:
    VideoControls();
    ~VideoControls();

    // Whether an <audio controls> gets a bar. BISCOTTI_WEB_AUDIO_CONTROLS.
    void setAudioBars(bool on) { m_audioBars = on; }
    // Whether a <video>'s showing subtitles and captions draw over its box. BISCOTTI_WEB_CAPTIONS.
    void setCaptions(bool on) { m_captions = on; }
    // Whether a <video> in the page shows the spinner while it waits. BISCOTTI_WEB_INLINE_SPINNER.
    void setInlineSpinner(bool on) { m_inlineSpinnerOn = on; }
    // Whether a <video> with captions, variants or speeds gets the settings button, and CC opens the
    // track list for two tracks or more. BISCOTTI_WEB_PLAYER_MENU.
    void setMenu(bool on) { m_menu = on; }

    // The media pictures from Skin.dat's bytes, from skinFrom, and the player's speaker picture, a
    // GTX file, which goes to layer as a texture. Once, at startup. Either can be empty or null.
    void load(const std::vector<uint8_t>& skin, const std::string& skinFrom, const Present::Asset* audioOnly, ScreenLayer&);

    // Each loop, with the page's media elements, how many view pixels a CSS pixel takes, and now in
    // seconds. True when what the controls draw changed.
    bool update(const std::vector<Biscotti::MediaElement>&, double scale, double now);
    // The quads for a screen that shows the view, viewWidth by viewHeight, at pageRect.
    void emit(std::vector<Quad>&, const Present::Rect& pageRect, int viewWidth, int viewHeight) const;

    // A touch going down at x, y in view pixels. True when a control takes it, so the page neither
    // scrolls nor gets the click.
    bool press(double x, double y, double now);
    void drag(double x, double y);
    void release(double x, double y);
    // The part the last press went down on, for the touch's log line.
    const char* touchedPart() const { return m_touchedPart; }

    // Sends the elements what the controls asked of them since the last call, and hands back the
    // code for the browser's dialog of an element that failed, 0 for none. captionsPicked gets the
    // element and track of each Captions command.
    int send(Biscotti::Tab&, const std::function<void(const Biscotti::MediaElement&, int track)>& captionsPicked = { });

    // The <video> elements that started playing since the last call, by id.
    std::vector<uint64_t> takePlayStarts() { return std::move(m_playStarts); }
    // The element whose fullscreen button was clicked since the last call, 0 for none.
    uint64_t takeFullscreenRequest() { return std::exchange(m_fullscreenRequest, 0); }
    // The element whose settings button, or whose CC with two tracks or more, was clicked since the
    // last call, 0 for none, and which list it asks for.
    struct MenuRequest {
        uint64_t id { 0 };
        Present::MediaControls::Controls::MenuAsk ask { Present::MediaControls::Controls::MenuAsk::None };
    };
    MenuRequest takeMenuRequest() { return std::exchange(m_menuRequest, MenuRequest { }); }

    // For the full-screen player on an element: its spinner and the TV's line, and going back to
    // the page, which pauses it with the pause mark if it plays.
    Present::MediaControls::Spinner spinner(uint64_t id, double now) const;
    Present::MediaControls::TvNotice tvNotice(uint64_t id) const;
    void leftFullscreen(uint64_t id, double now, Biscotti::MediaInput from);

private:
    struct Entry;

    Entry* entryAt(double x, double y);
    void render(Entry&);

    std::map<uint64_t, std::unique_ptr<Entry>> m_entries;
    // Elements that had played and left with their page, for a page back from the cache.
    Present::MediaControls::StartedIds m_away;
    double m_scale { 1 };
    bool m_audioBars { true };
    bool m_captions { true };
    bool m_inlineSpinnerOn { true };
    bool m_menu { true };
    // The element the touch went down on, 0 for none.
    uint64_t m_touched { 0 };
    // Skin.dat's pictures by control and state, straight RGBA.
    enum Art { Play, OverlayPlay, Pause, Fullscreen, Thumb, ArtCount };
    Image m_art[ArtCount][4];
    // CC off and on, the full-screen player's picture.
    static constexpr int kCcArtWidth = 72;
    static constexpr int kCcArtHeight = 40;
    Image m_ccArt[2];
    // The fullscreen button's pictures with the arrows in, for a video in the page's own fullscreen,
    // and the settings gear in Skin.dat's gray.
    Image m_exitArt[4];
    Image m_gearArt;
    const char* m_touchedPart { "none" };
    // The speaker picture as a layer texture, -1 for none.
    int m_audioOnly { -1 };
    std::unique_ptr<Scene> m_pauseMark;
    std::unique_ptr<Scene> m_inlineSpinner;
    std::vector<uint64_t> m_playStarts;
    uint64_t m_fullscreenRequest { 0 };
    MenuRequest m_menuRequest;
};

} // namespace BiscottiWeb
