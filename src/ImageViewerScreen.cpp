#include "ImageViewerScreen.h"

#include "CanvasIv.h"
#include "Clipboard.h"
#include "LoadingIcon.h"
#include "ToolbarIv.h"
#include "ViewerToolbar.h"

#include <algorithm>
#include <cmath>

namespace BiscottiWeb {

namespace {

namespace V = browser_ui::CanvasIv;
namespace T = browser_ui::ToolbarIv;
namespace I = browser_ui::LoadingIcon;

constexpr double kFramesPerMs = ViewerBar::kFramesPerMs;
constexpr float kRootX = 427;
constexpr float kRootY = 240;

} // namespace

ImageViewerScreen::ImageViewerScreen()
    : m_toolbar(T::kLayout)
    , m_canvas(V::kLayout)
{
}

ImageViewerScreen::~ImageViewerScreen() = default;

bool ImageViewerScreen::open(const std::string& url, const std::string& baseURL, int width, int height, uint32_t* pixels, int stride, double now)
{
    std::string page = imageViewerPage(url);
    if (page.empty())
        return false;
    m_width = width;
    m_height = height;
    m_url = url;
    m_title.clear();
    m_load = ImageLoad::Loading;
    m_imageWidth = m_imageHeight = 0;
    m_zoom.reset();
    m_pressed = ViewerButton::None;
    m_decided = ViewerButton::None;
    m_press.clear();
    m_loadedAt = -1;
    m_closeAt = -1;
    m_closeKey = false;
    m_bar.reset();
    m_opened = now;
    Biscotti::ViewClient view;
    view.titleChanged = [this](const std::string& title) { m_title = title; };
    m_tab = std::make_unique<Biscotti::Tab>(width, height, std::move(view), Biscotti::TabClient { }, pixels, stride);
    m_tab->view().loadHTML(page, baseURL);
    return true;
}

void ImageViewerScreen::close()
{
    m_tab.reset();
    m_closeAt = -1;
}

void ImageViewerScreen::beginClose(bool key, double now)
{
    if (!m_tab || closing())
        return;
    m_closeAt = now;
    m_closeKey = key;
    m_pressed = ViewerButton::None;
    if (!key)
        m_decided = ViewerButton::Close;
}

bool ImageViewerScreen::closeDone(double now) const
{
    return closing() && (now - m_closeAt) * kFramesPerMs >= T::kLayout.animations[m_bar.top() ? T::Anim_FrameOutT : T::Anim_FrameOutB].frames;
}

bool ImageViewerScreen::poll()
{
    if (!m_tab || m_load != ImageLoad::Loading)
        return false;
    m_load = imageLoadFromTitle(m_title, m_imageWidth, m_imageHeight);
    return m_load != ImageLoad::Loading;
}

bool ImageViewerScreen::zoom(int direction)
{
    if (!m_tab || !m_zoom.step(direction))
        return false;
    m_tab->setScale(m_zoom.scale(), m_width / 2, m_height / 2);
    return true;
}

void ImageViewerScreen::pan(int dx, int dy)
{
    if (!m_tab || !m_zoom.canZoomOut())
        return;
    // A drag moves the picture with the finger, in view pixels for the GamePad's.
    m_tab->view().scroll(-dx * m_width / 854, -dy * m_height / 480);
}

bool ImageViewerScreen::enabled(ViewerButton button) const
{
    switch (button) {
    case ViewerButton::Close:
        return true;
    case ViewerButton::ZoomOut:
        return m_load == ImageLoad::Loaded && m_zoom.canZoomOut();
    case ViewerButton::ZoomIn:
        return m_load == ImageLoad::Loaded && m_zoom.canZoomIn();
    // The clipboard keeps up to Clipboard::kMost bytes, and a cut address would copy as another one.
    case ViewerButton::CopyUrl:
        return !m_url.empty() && m_url.size() <= Clipboard::kMost;
    case ViewerButton::Display:
        return m_displayAllowed;
    case ViewerButton::None:
        return false;
    }
    return false;
}

void ImageViewerScreen::emit(std::vector<Quad>& quads, double now)
{
    if (!m_tab)
        return;
    float in = static_cast<float>(std::max(0.0, now - m_opened) * kFramesPerMs);

    // What each button plays follows what the touch held and used since the last draw.
    if (m_stateMotion) {
        int decided = m_decided == ViewerButton::None ? -1 : static_cast<int>(m_decided);
        m_press.update(m_pressed == ViewerButton::None ? -1 : static_cast<int>(m_pressed), decided, now);
        m_decided = ViewerButton::None;
        if (m_closeKey) {
            m_closeKey = false;
            m_press.key(static_cast<int>(ViewerButton::Close), false, now);
        }
        if (m_load != ImageLoad::Loading && m_loadedAt < 0)
            m_loadedAt = now;
    }
    float outFrame = m_stateMotion && m_loadedAt >= 0 ? static_cast<float>(std::max(0.0, now - m_loadedAt) * kFramesPerMs) : -1;
    bool leaving = outFrame >= 0 && outFrame < I::kLayout.animations[I::Anim_OutViewer].frames;

    // The canvas only for its spinner: the picture is the page under the shell, black around it.
    if (m_load == ImageLoad::Loading || leaving) {
        m_canvas.reset();
        m_canvas.setVisible(V::P_BG, false);
        m_canvas.setVisible(V::P_ImageMask, false);
        m_canvas.setVisible(V::P_ImageAlpha, false);
        m_canvas.setVisible(V::N_ImageExp, false);
        if (Scene* spinner = m_canvas.part(V::L_WaitIcon)) {
            float frames = static_cast<float>(spinner->layout().animations[I::Anim_Default].frames);
            spinner->animate(I::Anim_Default, std::fmod(in, frames));
            // It fades in as the viewer opens and out once the picture is there.
            if (m_stateMotion)
                spinner->animate(leaving ? I::Anim_OutViewer : I::Anim_In, leaving ? outFrame : std::min(in, static_cast<float>(I::kLayout.animations[I::Anim_In].frames)));
        }
        m_canvas.emit(quads, kRootX, kRootY);
    }

    poseViewerToolbar(m_toolbar, m_bar.top(), m_bar.moveFrame(now), in, m_pressed, [this](ViewerButton button) { return enabled(button); },
        m_stateMotion ? &m_press : nullptr, now, closing() ? static_cast<float>((now - m_closeAt) * kFramesPerMs) : -1.0f);
    m_toolbar.emit(quads, kRootX, kRootY);
}

bool ImageViewerScreen::moving(double now) const
{
    // The buttons' Decide and Unselect, and the spinner's way out, run on after the touch lets go.
    bool settling = m_stateMotion && (closing() || m_press.running(now) || m_decided != ViewerButton::None
        || m_loadedAt < 0 || (now - m_loadedAt) * kFramesPerMs < I::kLayout.animations[I::Anim_OutViewer].frames);
    return m_tab
        && (m_load == ImageLoad::Loading || settling || m_bar.moveFrame(now) >= 0
            || (now - m_opened) * kFramesPerMs < T::kLayout.animations[T::Anim_FrameInB].frames);
}

} // namespace BiscottiWeb
