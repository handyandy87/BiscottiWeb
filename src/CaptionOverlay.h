// A video's subtitles and captions as one picture over its own: Present::Captions places the cues,
// and this draws them with Cairo, white on 80% black boxes, each character in the first of the
// console's fonts that has it for the console's language. It draws again only when the cues or the
// picture's size change, on the thread that drives the page.

#pragma once

#include "Captions.h"
#include "Scene.h"

#include <string>
#include <vector>

namespace BiscottiWeb {

class CaptionOverlay {
public:
    // The console's language, en, ja, ko, zh-CN and so on, which orders the fonts.
    static void setLanguage(const std::string&);

    // The cues over a width by height picture, the font never under minFontSize. True when what it
    // draws changed.
    bool update(const std::vector<Biscotti::MediaCue>&, double width, double height, double minFontSize);

    bool empty() const { return m_image.width == 0; }
    // Where the drawing sits in the picture, and its size, in the picture's pixels.
    double x() const { return m_x; }
    double y() const { return m_y; }
    double width() const { return m_image.width; }
    double height() const { return m_image.height; }
    const Image& image() const { return m_image; }

    // The full-screen player's CC button, width by height: CC in white on a dark box with a light
    // edge while the cues show, in gray on the box alone while they don't.
    static Image buttonImage(bool on, int width, int height);
    // The settings button's gear, width by height, in color 0xRRGGBB at alpha on nothing.
    static Image gearImage(int width, int height, uint32_t color, double alpha = 1);
    // The full-screen player's transport buttons on CC's box, width by height: 0 previous, 1 back
    // 10 s, 2 on 10 s, 3 next, in white with a light edge while lit (touched or pointed at), in light
    // gray on the box alone otherwise.
    static Image transportImage(int button, bool lit, int width, int height);

    // A quad for the picture's top left at left, top on a screen, scale screen pixels to each of the
    // picture's, lifted by lift of the picture's pixels.
    void emit(std::vector<Quad>&, double left, double top, double scaleX, double scaleY, double lift = 0) const;

private:
    std::vector<Biscotti::MediaCue> m_cues;
    double m_width { 0 };
    double m_height { 0 };
    double m_minFontSize { 0 };
    Image m_image;
    double m_x { 0 };
    double m_y { 0 };
};

// Skin.dat's full-screen picture with its arrows turned to point in: each quarter inside its frame
// turned half way round, for the button that leaves a page's fullscreen.
Image exitFullscreenImage(const Image& enter);

// A quad that draws image over x, y, width, height in screen pixels.
void emitImage(std::vector<Quad>&, const Image&, double x, double y, double width, double height);

} // namespace BiscottiWeb
