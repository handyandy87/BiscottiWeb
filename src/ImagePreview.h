// The console browser's image viewer, the parts that need nothing of the console: the page that
// shows one image fitted on black, what its title says about the load, the zoom steps, and the
// ToolbarIv buttons a touch lands on.
#pragma once

#include <algorithm>
#include <cstdio>
#include <string>

namespace BiscottiWeb {

// Only an image the viewer can ask for by itself: http, https or a data: image.
inline bool viewableImage(const std::string& url)
{
    auto starts = [&](const char* prefix) {
        size_t length = std::char_traits<char>::length(prefix);
        if (url.size() < length)
            return false;
        for (size_t at = 0; at < length; ++at) {
            char c = url[at];
            if (c >= 'A' && c <= 'Z')
                c = static_cast<char>(c - 'A' + 'a');
            if (c != prefix[at])
                return false;
        }
        return true;
    };
    return starts("http://") || starts("https://") || starts("data:image/");
}

inline std::string escapeAttribute(const std::string& text)
{
    std::string out;
    for (char c : text) {
        switch (c) {
        case '&':
            out += "&amp;";
            break;
        case '"':
            out += "&quot;";
            break;
        case '\'':
            out += "&#39;";
            break;
        case '<':
            out += "&lt;";
            break;
        case '>':
            out += "&gt;";
            break;
        default:
            out += c;
        }
    }
    return out;
}

// The title the viewer's page takes once its image has loaded, then its size, or once it failed.
constexpr const char* kImageLoaded = "biscottiweb-image-loaded ";
constexpr const char* kImageFailed = "biscottiweb-image-failed";

// The page that shows url in the middle of black, as big as fits and never past its own size, and
// says through its title how the load went. Empty for an address the viewer won't load.
inline std::string imageViewerPage(const std::string& url)
{
    if (!viewableImage(url))
        return { };
    return "<!DOCTYPE html><html><head><meta charset=\"utf-8\"><title></title><style>"
           "html,body{margin:0;width:100%;height:100%;background:#000;overflow:hidden}"
           "body{display:flex;align-items:center;justify-content:center}"
           "img{max-width:100%;max-height:100%;object-fit:contain}"
           "</style></head><body><img alt=\"\" src=\""
        + escapeAttribute(url)
        + "\" onload=\"document.title='" + kImageLoaded + "'+this.naturalWidth+'x'+this.naturalHeight\""
          " onerror=\"document.title='" + kImageFailed + "'\"></body></html>";
}

enum class ImageLoad {
    Loading,
    Loaded,
    Failed,
};

// What the viewer's page title says, with the image's size once it loaded.
inline ImageLoad imageLoadFromTitle(const std::string& title, int& width, int& height)
{
    if (title == kImageFailed)
        return ImageLoad::Failed;
    std::string loaded = kImageLoaded;
    if (title.compare(0, loaded.size(), loaded))
        return ImageLoad::Loading;
    width = height = 0;
    if (sscanf(title.c_str() + loaded.size(), "%dx%d", &width, &height) != 2)
        width = height = 0;
    return ImageLoad::Loaded;
}

// The zoom steps the toolbar's minus and plus go through, the fit being 1.
class ImageZoom {
public:
    static constexpr double kSteps[] = { 1, 1.5, 2, 3, 4 };
    static constexpr int kCount = sizeof(kSteps) / sizeof(kSteps[0]);

    double scale() const { return kSteps[m_step]; }
    bool canZoomOut() const { return m_step > 0; }
    bool canZoomIn() const { return m_step + 1 < kCount; }
    // False at the end that way.
    bool step(int direction)
    {
        int next = std::clamp(m_step + direction, 0, kCount - 1);
        if (next == m_step)
            return false;
        m_step = next;
        return true;
    }
    void reset() { m_step = 0; }

private:
    int m_step { 0 };
};

enum class ViewerButton {
    None,
    Close,
    CopyUrl,
    ZoomOut,
    ZoomIn,
    Display,
};

// Where ToolbarIv's bar is: along the bottom with the picture on both screens, or along the top once
// Display sent the picture to the TV alone. BtoT and TtoB take kMoveFrames at 60 per second.
class ViewerBar {
public:
    static constexpr double kMoveFrames = 20;
    static constexpr double kFramesPerMs = 60 / 1000.0;

    bool top() const { return m_top; }
    // False while the last move is still going, which leaves the press alone.
    bool toggle(double nowMs)
    {
        if (moveFrame(nowMs) >= 0)
            return false;
        m_top = !m_top;
        m_movedAt = nowMs;
        return true;
    }
    // The frame of BtoT or TtoB the bar is on, or -1 at rest.
    double moveFrame(double nowMs) const
    {
        if (m_movedAt < 0)
            return -1;
        double frame = std::max(0.0, nowMs - m_movedAt) * kFramesPerMs;
        return frame < kMoveFrames ? frame : -1;
    }
    void reset()
    {
        m_top = false;
        m_movedAt = -1;
    }

private:
    bool m_top { false };
    double m_movedAt { -1 };
};

// ToolbarIv's touch boxes along the GamePad's bottom, or its top with the bar there: Close, Copy
// Image Location, zoom out, zoom in and the display switch, 52 px tall from y 430 (the top's end at
// y 50).
inline ViewerButton viewerButtonAt(int x, int y, bool top = false)
{
    if (top ? y >= 50 : (y < 430 || y >= 482))
        return ViewerButton::None;
    if (x >= 0 && x < 100)
        return ViewerButton::Close;
    if (x >= 100 && x < 554)
        return ViewerButton::CopyUrl;
    if (x >= 554 && x < 654)
        return ViewerButton::ZoomOut;
    if (x >= 654 && x < 754)
        return ViewerButton::ZoomIn;
    if (x >= 754 && x < 854)
        return ViewerButton::Display;
    return ViewerButton::None;
}

} // namespace BiscottiWeb
