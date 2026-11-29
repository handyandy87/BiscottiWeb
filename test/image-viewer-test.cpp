// Mac checks of ImagePreview.h: which images the viewer loads, the page it loads them in, what its
// title says, the zoom steps and the toolbar's touch boxes.
#include "../src/ImagePreview.h"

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

static void page()
{
    CHECK(viewableImage("https://example.com/a.jpg"));
    CHECK(viewableImage("HTTP://example.com/a.png"));
    CHECK(viewableImage("data:image/png;base64,AAAA"));
    CHECK(!viewableImage("javascript:alert(1)"));
    CHECK(!viewableImage("data:text/html,<b>"));
    CHECK(!viewableImage("file:///vol/content/a.png"));
    CHECK(!viewableImage(""));
    CHECK(imageViewerPage("javascript:alert(1)").empty());

    // The address can't get out of its attribute.
    auto html = imageViewerPage("https://example.com/a.jpg?x=\"><script>&'");
    CHECK(html.find("<script>") == std::string::npos);
    CHECK(html.find("src=\"https://example.com/a.jpg?x=&quot;&gt;&lt;script&gt;&amp;&#39;\"") != std::string::npos);
    CHECK(html.find("background:#000") != std::string::npos);
    CHECK(html.find("onerror=\"document.title='biscottiweb-image-failed'\"") != std::string::npos);
}

static void titles()
{
    int width = -1;
    int height = -1;
    CHECK(imageLoadFromTitle("", width, height) == ImageLoad::Loading);
    CHECK(imageLoadFromTitle("a.jpg (JPEG Image, 10 x 10 pixels)", width, height) == ImageLoad::Loading);
    CHECK(imageLoadFromTitle("biscottiweb-image-failed", width, height) == ImageLoad::Failed);
    CHECK(imageLoadFromTitle("biscottiweb-image-loaded 640x480", width, height) == ImageLoad::Loaded);
    CHECK(width == 640 && height == 480);
    CHECK(imageLoadFromTitle("biscottiweb-image-loaded x", width, height) == ImageLoad::Loaded);
    CHECK(width == 0 && height == 0);
}

static void zoom()
{
    ImageZoom zoom;
    CHECK(zoom.scale() == 1);
    CHECK(!zoom.canZoomOut() && zoom.canZoomIn());
    CHECK(!zoom.step(-1));
    CHECK(zoom.step(1) && zoom.scale() == 1.5);
    CHECK(zoom.step(1) && zoom.step(1) && zoom.step(1));
    CHECK(zoom.scale() == 4 && !zoom.canZoomIn() && zoom.canZoomOut());
    CHECK(!zoom.step(1));
    zoom.reset();
    CHECK(zoom.scale() == 1);
}

static void toolbar()
{
    CHECK(viewerButtonAt(50, 450) == ViewerButton::Close);
    CHECK(viewerButtonAt(300, 450) == ViewerButton::CopyUrl);
    CHECK(viewerButtonAt(600, 431) == ViewerButton::ZoomOut);
    CHECK(viewerButtonAt(700, 479) == ViewerButton::ZoomIn);
    CHECK(viewerButtonAt(800, 450) == ViewerButton::Display);
    CHECK(viewerButtonAt(50, 429) == ViewerButton::None);
    CHECK(viewerButtonAt(427, 240) == ViewerButton::None);
}

static void bar()
{
    ViewerBar bar;
    CHECK(!bar.top() && bar.moveFrame(100) < 0);
    CHECK(bar.toggle(1000) && bar.top());
    CHECK(bar.moveFrame(1000) == 0);
    CHECK(bar.moveFrame(1000 + 10 / ViewerBar::kFramesPerMs) > 9.99 && bar.moveFrame(1000 + 10 / ViewerBar::kFramesPerMs) < 10.01);
    // A press while it moves leaves it where it was going.
    CHECK(!bar.toggle(1100) && bar.top());
    CHECK(bar.moveFrame(1000 + 20 / ViewerBar::kFramesPerMs) < 0);
    CHECK(bar.toggle(2000) && !bar.top());
    bar.reset();
    CHECK(!bar.top() && bar.moveFrame(2001) < 0);

    // At the top the boxes sit the same way along the top edge.
    CHECK(viewerButtonAt(50, 20, true) == ViewerButton::Close);
    CHECK(viewerButtonAt(300, 0, true) == ViewerButton::CopyUrl);
    CHECK(viewerButtonAt(800, 49, true) == ViewerButton::Display);
    CHECK(viewerButtonAt(50, 50, true) == ViewerButton::None);
    CHECK(viewerButtonAt(50, 450, true) == ViewerButton::None);
    CHECK(viewerButtonAt(50, 20) == ViewerButton::None);
}

int main()
{
    page();
    titles();
    zoom();
    toolbar();
    bar();
    if (failures) {
        std::printf("image-viewer-test: %d failed\n", failures);
        return 1;
    }
    std::printf("image-viewer-test: ok\n");
    return 0;
}
