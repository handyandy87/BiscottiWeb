// Image Preview: one image on its own over the whole GamePad, with the console browser's ToolbarIv
// along the bottom and CanvasIv's spinner while it loads. The image is a page of its own in a Tab
// that paints where the browser's tabs do, so the engine decodes whatever it can show. The browser
// hides the tab showing while it's up and shows it again after. Display sends the picture to the
// TV alone and the bar to the top of the GamePad.
#pragma once

#include "ImagePreview.h"
#include "Scene.h"
#include "StateMotion.h"
#include "BiscottiBrowsing.h"

#include <memory>

namespace BiscottiWeb {

class ImageViewerScreen {
public:
    ImageViewerScreen();
    ~ImageViewerScreen();

    // Loads url in a page with baseURL's origin, so the request goes out the way the page's own
    // would. False for an address the viewer won't load.
    bool open(const std::string& url, const std::string& baseURL, int width, int height, uint32_t* pixels, int stride, double now);
    void close();
    bool isOpen() const { return m_tab != nullptr; }
    const std::string& url() const { return m_url; }
    Biscotti::View& view() { return m_tab->view(); }

    // True once, when the load ended either way.
    bool poll();
    ImageLoad load() const { return m_load; }
    int imageWidth() const { return m_imageWidth; }
    int imageHeight() const { return m_imageHeight; }

    // A zoom step that way, false at the end.
    bool zoom(int direction);
    double scale() const { return m_zoom.scale(); }
    // A drag on the picture, in GamePad pixels, which moves it while it's zoomed in.
    void pan(int dx, int dy);
    bool enabled(ViewerButton) const;
    // Whether Display works, or stays grayed out.
    void allowDisplay(bool allowed) { m_displayAllowed = allowed; }
    // Display: the picture goes to the TV alone with the bar along the top, or back to both screens.
    // False while the bar is still moving.
    bool toggleDisplay(double now) { return m_bar.toggle(now); }
    bool tvOnly() const { return m_bar.top(); }
    void setPressed(ViewerButton button) { m_pressed = button; }
    // Whether the buttons play Decide and Unselect and the spinner its In and Out, as the stock
    // layouts do, and a button a touch lifted on, for its Decide.
    void setStateMotion(bool on) { m_stateMotion = on; }
    void decided(ViewerButton button) { m_decided = button; }
    // Close or B starts the bar sliding out over FrameOut, with Close playing Decide or the GamePad
    // button KeyDecide, and the viewer is done once it has. Without the state motion the browser
    // closes it at once.
    void beginClose(bool key, double now);
    bool closing() const { return m_closeAt >= 0; }
    bool closeDone(double now) const;

    void emit(std::vector<Quad>&, double now);
    // Whether the next frame draws something new: the spinner turning or the toolbar coming in or moving.
    bool moving(double now) const;

private:
    std::unique_ptr<Biscotti::Tab> m_tab;
    std::string m_url;
    int m_width { 0 };
    int m_height { 0 };
    std::string m_title;
    ImageLoad m_load { ImageLoad::Loading };
    int m_imageWidth { 0 };
    int m_imageHeight { 0 };
    ImageZoom m_zoom;
    ViewerButton m_pressed { ViewerButton::None };
    bool m_stateMotion { false };
    ViewerButton m_decided { ViewerButton::None };
    PressMotion m_press;
    // When the load first showed as ended, for the spinner's way out, and negative until then.
    double m_loadedAt { -1 };
    double m_closeAt { -1 };
    bool m_closeKey { false };
    double m_opened { 0 };
    ViewerBar m_bar;
    bool m_displayAllowed { true };
    Scene m_toolbar;
    Scene m_canvas;
};

} // namespace BiscottiWeb
