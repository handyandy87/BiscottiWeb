// When the full-screen player opens for a <video>. BISCOTTI_WEB_VIDEO_INLINE=0 is the console
// browser's rule: a play start of a video without playsinline opens it. Otherwise a video plays in
// the page, and the player opens for the fullscreen button on the video's controls, for a play
// start while the page has that video in fullscreen, and for a page that puts a playing video
// without playsinline into fullscreen. A video with no area in the page to play in opens it too: the
// video of a media document (a link to a video file, or its address typed in), and a page's video
// that is hidden, empty, off screen or not in the page. Audio never needs an area and plays where it is.
// A page's fullscreen request on a <video> opens it too, playing or not.
#pragma once

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <vector>

namespace BiscottiWeb {

class PlayerPolicy {
public:
    // BISCOTTI_WEB_VIDEO_INLINE from the environment: on unless it is 0.
    static bool inlineFrom(const char* value) { return !value || strcmp(value, "0"); }

    // BISCOTTI_WEB_PAGE_FULLSCREEN from the environment: off unless it is 1.
    static bool pageFullscreenFrom(const char* value) { return value && !strcmp(value, "1"); }

    // Whether a video in the page's own fullscreen element stays in the page, with the page's
    // captions and controls over it, instead of opening the player.
    static bool keptInPage(bool pageFullscreen, bool fullscreenAround, int captionTracks)
    {
        return pageFullscreen && fullscreenAround && !captionTracks;
    }

    // BISCOTTI_WEB_VIDEO_AREA from the environment: on unless it is 0.
    static bool areaRuleFrom(const char* value) { return !value || strcmp(value, "0"); }

    // The smallest box of a video that counts as a player area in the page, in view pixels.
    static constexpr int kMinAreaWidth = 64;
    static constexpr int kMinAreaHeight = 36;

    // Whether a video has an area in the page: laid out and visible inside the view (the engine's
    // shown) with a box of at least kMinAreaWidth by kMinAreaHeight. Measured at the play start, so a
    // video that is shown or resized later keeps the choice made then.
    static bool hasArea(bool shown, int boxWidth, int boxHeight)
    {
        return shown && boxWidth >= kMinAreaWidth && boxHeight >= kMinAreaHeight;
    }

    // What the engine measured of a video at a play start.
    struct Measure {
        bool shown { false };
        bool inViewport { false };
        // The element has a renderer.
        bool rendered { false };
        int width { 0 };
        int height { 0 };
    };

    // An element handed to the player keeps the area it had there. One with no renderer when it comes
    // back has no box to measure, which says nothing about the page, so it has the area it had.
    void handedToPlayer(uint64_t id, bool hadArea)
    {
        m_handed.erase(std::remove_if(m_handed.begin(), m_handed.end(), [&](auto& one) { return one.id == id; }), m_handed.end());
        m_handed.push_back({ id, hadArea });
    }
    bool fromPlayer(uint64_t id) const
    {
        return std::any_of(m_handed.begin(), m_handed.end(), [&](auto& one) { return one.id == id; });
    }
    // A page loading forgets them.
    void forgetPlayerElements() { m_handed.clear(); }

    // Whether the video has an area in the page now.
    bool areaOf(uint64_t id, const Measure& measure) const
    {
        if (!measure.rendered) {
            for (auto& one : m_handed) {
                if (one.id == id)
                    return one.hadArea;
            }
        }
        return hasArea(measure.shown, measure.width, measure.height);
    }

    void setInline(bool on) { m_inline = on; }
    void setAreaRule(bool on) { m_area = on; }
    void setPageFullscreen(bool on) { m_pageFullscreen = on; }
    bool areaRule() const { return m_area; }
    bool videoInline() const { return m_inline; }

    // A <video> started playing: pageFullscreen is whether the page's fullscreen element is it or
    // holds it.
    bool playStartOpens(bool video, bool playsInline, bool pageFullscreen) const
    {
        if (!video)
            return false;
        return m_inline ? pageFullscreen && !playsInline : !playsInline;
    }

    // What a <video> that started playing needs, as the engine describes it.
    struct Start {
        bool video { false };
        bool playsInline { false };
        // The page's fullscreen element is it or holds it.
        bool pageFullscreen { false };
        // The video of a media document.
        bool mediaDocument { false };
        // hasArea() of its box.
        bool area { false };
        // No style or layout was pending when the box was measured. A video with no area before
        // that is asked again on a later pass.
        bool settled { true };
        // Its readyState, and hasVideo, which only means something from readyState 1 on.
        int readyState { 0 };
        bool hasVideo { false };
    };

    enum class Choice { Stay, Open, Wait };

    // The choice at a play start. Wait is for a video with no area before its metadata says whether
    // it has a picture at all: a <video> that only carries sound stays, so ask again on a later pass.
    Choice choose(const Start& start) const
    {
        if (playStartOpens(start.video, start.playsInline, start.pageFullscreen))
            return Choice::Open;
        if (!start.video || !m_inline || !m_area || (start.area && !start.mediaDocument))
            return Choice::Stay;
        if (!start.settled || start.readyState < 1)
            return Choice::Wait;
        return start.hasVideo ? Choice::Open : Choice::Stay;
    }

    // Once a pass, with the video the page has in fullscreen (0 for none) and whether it has
    // playsinline and is playing. True on the pass the page put it there, if it is playing then.
    // direct is the page's fullscreen element being the <video> itself rather than a box around it:
    // that opens it playing or not, unless BISCOTTI_WEB_PAGE_FULLSCREEN=1 keeps the paused one in the page.
    bool fullscreenOpens(uint64_t id, bool playsInline, bool playing, bool direct = false)
    {
        bool rose = id && id != m_fullscreen;
        m_fullscreen = id;
        if (!m_inline || !rose)
            return false;
        if (direct && !m_pageFullscreen)
            return true;
        return !playsInline && playing;
    }

private:
    struct Handed {
        uint64_t id;
        bool hadArea;
    };
    std::vector<Handed> m_handed;
    bool m_inline { true };
    bool m_area { true };
    bool m_pageFullscreen { false };
    uint64_t m_fullscreen { 0 };
};

} // namespace BiscottiWeb
