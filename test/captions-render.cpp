// The captions test page's cues drawn on the Mac by CaptionOverlay, the code the console runs, over a
// stand-in page and picture: inline at 640x360 and 320x180, scrolled, and in the full-screen player on
// the TV and the GamePad. Each scene checks the cues' quad against the video box, and the whole goes
// to <out>/captions-*.png and a sheet. Cue timing here is a plain start <= t < end over a small reader
// of the file, where the console has WebCore's. Text comes from the Mac's fonts. Needs MacPorts' cairo.

#include "CaptionOverlay.h"

#include <cairo.h>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

using namespace BiscottiWeb;
namespace C = Present::Captions;

uint32_t BiscottiWeb::newImageSerial()
{
    static uint32_t serial;
    return ++serial;
}

namespace {

int failures = 0;

void check(bool ok, const std::string& what)
{
    if (!ok) {
        std::printf("FAIL: %s\n", what.c_str());
        ++failures;
    }
}

struct TimedCue {
    double start;
    double end;
    Biscotti::MediaCue cue;
};

double readTime(const std::string& text)
{
    double total = 0;
    std::stringstream in(text);
    std::string part;
    while (std::getline(in, part, ':'))
        total = total * 60 + std::stod(part);
    return total;
}

// Blocks with a timing line, its settings, and the text under it up to a blank line.
std::vector<TimedCue> readVtt(const std::string& path)
{
    std::ifstream file(path);
    std::vector<TimedCue> cues;
    std::string line;
    TimedCue* open = nullptr;
    while (std::getline(file, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        size_t arrow = line.find("-->");
        if (arrow != std::string::npos) {
            cues.push_back({ });
            open = &cues.back();
            std::stringstream rest(line.substr(arrow + 3));
            std::string end;
            rest >> end;
            open->start = readTime(line.substr(0, arrow));
            open->end = readTime(end);
            std::string setting;
            while (rest >> setting) {
                size_t colon = setting.find(':');
                std::string name = setting.substr(0, colon), value = setting.substr(colon + 1);
                bool percent = !value.empty() && value.back() == '%';
                if (name == "line") {
                    open->cue.line = std::stod(value);
                    open->cue.snapToLines = !percent;
                } else if (name == "position")
                    open->cue.position = std::stod(value);
                else if (name == "size")
                    open->cue.size = std::stod(value);
                else if (name == "align")
                    open->cue.align = value == "start" ? 0 : value == "center" ? 1 : value == "end" ? 2 : value == "left" ? 3 : 4;
            }
            continue;
        }
        if (line.empty()) {
            open = nullptr;
            continue;
        }
        if (open)
            open->cue.text += (open->cue.text.empty() ? "" : "\n") + line;
    }
    return cues;
}

std::vector<Biscotti::MediaCue> activeAt(const std::vector<TimedCue>& cues, double time)
{
    std::vector<Biscotti::MediaCue> out;
    for (auto& cue : cues) {
        if (cue.start <= time && time < cue.end)
            out.push_back(cue.cue);
    }
    return out;
}

// A stand-in picture: sky that goes to white at the bottom, where light cues would be hardest to read.
void drawPicture(cairo_t* cr, double x, double y, double width, double height)
{
    cairo_pattern_t* sky = cairo_pattern_create_linear(0, y, 0, y + height);
    cairo_pattern_add_color_stop_rgb(sky, 0, 0.18, 0.3, 0.5);
    cairo_pattern_add_color_stop_rgb(sky, 0.6, 0.75, 0.8, 0.85);
    cairo_pattern_add_color_stop_rgb(sky, 1, 1, 1, 1);
    cairo_rectangle(cr, x, y, width, height);
    cairo_set_source(cr, sky);
    cairo_fill(cr);
    cairo_pattern_destroy(sky);
}

void label(cairo_t* cr, double x, double y, double size, const std::string& text, double gray = 0.15)
{
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
    cairo_set_source_rgb(cr, gray, gray, gray);
    cairo_move_to(cr, x, y);
    cairo_show_text(cr, text.c_str());
}

// The quads drawn as the GPU would, their image stretched over the corners.
void drawQuads(cairo_t* cr, const std::vector<Quad>& quads)
{
    for (auto& quad : quads) {
        const Image& image = *quad.image;
        cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, image.width, image.height);
        uint8_t* data = cairo_image_surface_get_data(surface);
        int stride = cairo_image_surface_get_stride(surface);
        for (int y = 0; y < image.height; ++y) {
            for (int x = 0; x < image.width; ++x) {
                const uint8_t* in = &image.rgba[(static_cast<size_t>(y) * image.width + x) * 4];
                uint32_t a = in[3];
                uint32_t pixel = a << 24 | (in[0] * a / 255) << 16 | (in[1] * a / 255) << 8 | (in[2] * a / 255);
                reinterpret_cast<uint32_t*>(data + y * stride)[x] = pixel;
            }
        }
        cairo_surface_mark_dirty(surface);
        cairo_save(cr);
        cairo_translate(cr, quad.x[0], quad.y[0]);
        cairo_scale(cr, (quad.x[1] - quad.x[0]) / image.width, (quad.y[2] - quad.y[0]) / image.height);
        cairo_set_source_surface(cr, surface, 0, 0);
        cairo_paint(cr);
        cairo_restore(cr);
        cairo_surface_destroy(surface);
    }
}

struct Box {
    double x, y, width, height;
};

// The quad over a box sits inside it, and inside its safe area.
void checkInside(const std::vector<Quad>& quads, const Box& box, const std::string& scene)
{
    for (auto& quad : quads) {
        double margin = C::kSafeMargin;
        check(quad.x[0] >= box.x + box.width * margin - 1 && quad.x[1] <= box.x + box.width * (1 - margin) + 1, scene + ": across, inside the safe area");
        check(quad.y[0] >= box.y + box.height * margin - 1 && quad.y[2] <= box.y + box.height * (1 - margin) + 1, scene + ": down, inside the safe area");
    }
}

constexpr int kPageWidth = 854;
constexpr int kPageHeight = 480;

// A page on the GamePad with the video at box, scrolled by scroll, its cues at time.
cairo_surface_t* inlineScene(const std::vector<TimedCue>& cues, double time, Box box, double scroll, const std::string& scene,
    double* quadY = nullptr)
{
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, kPageWidth, kPageHeight);
    cairo_t* cr = cairo_create(surface);
    cairo_set_source_rgb(cr, 1, 1, 1);
    cairo_paint(cr);
    box.y -= scroll;
    label(cr, 16, 40 - scroll, 26, "Subtitles and captions");
    label(cr, 16, 70 - scroll, 14, "Stand-in page: the box is where the page lays out the <video>.");
    drawPicture(cr, box.x, box.y, box.width, box.height);
    CaptionOverlay overlay;
    // The page at zoom 1, so the 16 px minimum is 16 view pixels.
    overlay.update(activeAt(cues, time), box.width, box.height, 16);
    std::vector<Quad> quads;
    overlay.emit(quads, box.x, box.y, 1, 1);
    checkInside(quads, box, scene);
    if (quadY && !quads.empty())
        *quadY = quads[0].y[0];
    drawQuads(cr, quads);
    char text[96];
    std::snprintf(text, sizeof text, "%s at %.0f s", scene.c_str(), time);
    label(cr, 16, kPageHeight - 12, 14, text, 0.4);
    cairo_destroy(cr);
    return surface;
}

// The full-screen player's picture on a screen, the cues over it, and on the GamePad the bar's area
// they lift clear of.
cairo_surface_t* fullscreenScene(const std::vector<TimedCue>& cues, double time, int width, int height, bool gamePad, const std::string& scene)
{
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t* cr = cairo_create(surface);
    cairo_set_source_rgb(cr, 0, 0, 0);
    cairo_paint(cr);
    // Sintel's trailer is 1920x818.
    auto picture = C::fitPicture(1920, 818, width, height, 1);
    drawPicture(cr, picture.x, picture.y, picture.width, picture.height);
    CaptionOverlay overlay;
    overlay.update(activeAt(cues, time), picture.width, picture.height, gamePad ? 20 : 24);
    double lift = 0;
    if (gamePad) {
        // ToolbarMv's touch row starts at 430 of 480.
        double barTop = 430 - picture.y;
        lift = C::liftFor(overlay.y() + overlay.height(), barTop);
        cairo_set_source_rgba(cr, 0.2, 0.2, 0.2, 0.9);
        cairo_rectangle(cr, 0, 430, width, 50);
        cairo_fill(cr);
        label(cr, 12, 462, 16, "ToolbarMv's row (stand-in)", 0.85);
    }
    std::vector<Quad> quads;
    overlay.emit(quads, picture.x, picture.y, 1, 1, lift);
    checkInside(quads, { picture.x, picture.y, picture.width, picture.height }, scene);
    if (gamePad) {
        for (auto& quad : quads)
            check(quad.y[2] <= 430 + 0.5, scene + ": the cues clear the bar");
    }
    drawQuads(cr, quads);
    char text[96];
    std::snprintf(text, sizeof text, "%s at %.0f s", scene.c_str(), time);
    label(cr, 12, 24, 16, text, 0.85);
    cairo_destroy(cr);
    return surface;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc < 3) {
        std::fprintf(stderr, "usage: captions-render <out dir> <captions.vtt>\n");
        return 2;
    }
    std::string out = argv[1];
    auto cues = readVtt(argv[2]);
    check(cues.size() == 12, "the test page's file has its 12 cues");

    struct Shot {
        std::string name;
        cairo_surface_t* surface;
    };
    std::vector<Shot> shots;
    const double times[] = { 1, 5, 9, 13, 17, 23, 27, 31, 35 };
    for (double time : times) {
        char name[64];
        std::snprintf(name, sizeof name, "inline-640-%02.0f", time);
        shots.push_back({ name, inlineScene(cues, time, { 16, 100, 640, 360 }, 0, "inline 640x360") });
    }
    double top = 0, scrolled = 0;
    shots.push_back({ "inline-320-23", inlineScene(cues, 23, { 16, 100, 320, 180 }, 0, "inline 320x180") });
    shots.push_back({ "inline-640-23-top", inlineScene(cues, 23, { 16, 100, 640, 360 }, 0, "not scrolled", &top) });
    shots.push_back({ "inline-640-23-scrolled", inlineScene(cues, 23, { 16, 100, 640, 360 }, 80, "scrolled 80 px", &scrolled) });
    check(std::fabs(top - scrolled - 80) < 0.01, "scrolling 80 px moves the cues 80 px with the box");
    for (double time : { 13.0, 17.0, 35.0 }) {
        char name[64];
        std::snprintf(name, sizeof name, "tv-%02.0f", time);
        shots.push_back({ name, fullscreenScene(cues, time, 1280, 720, false, "full screen, TV 1280x720") });
    }
    shots.push_back({ "gamepad-23", fullscreenScene(cues, 23, 854, 480, true, "full screen, GamePad with the bar") });

    for (auto& shot : shots)
        cairo_surface_write_to_png(shot.surface, (out + "/captions-" + shot.name + ".png").c_str());

    // The sheet: the stock side has nothing to show yet, ours in a grid at half size.
    const int columns = 3, cell = 427, cellHeight = 240;
    const int stockWidth = 300;
    std::vector<Shot> picked;
    for (auto& shot : shots) {
        if (shot.name != "inline-640-23-top")
            picked.push_back(shot);
    }
    int rows = (picked.size() + columns - 1) / columns;
    int sheetWidth = stockWidth + columns * cell + 8;
    int sheetHeight = 60 + rows * (cellHeight + 24);
    cairo_surface_t* sheet = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, sheetWidth, sheetHeight);
    cairo_t* cr = cairo_create(sheet);
    cairo_set_source_rgb(cr, 0.95, 0.95, 0.95);
    cairo_paint(cr);
    label(cr, 12, 32, 22, "WebVTT cues, #755. Left: stock. Right: ours, Mac render of CaptionOverlay (captions-*.png)");
    label(cr, 12, 80, 15, "Stock: no capture.");
    label(cr, 12, 100, 13, "No photo of the stock browser");
    label(cr, 12, 118, 13, "with a <track> yet. Console run");
    label(cr, 12, 136, 13, "list item 15 takes one.");
    for (size_t index = 0; index < picked.size(); ++index) {
        double x = stockWidth + (index % columns) * cell, y = 48 + (index / columns) * (cellHeight + 24);
        cairo_surface_t* surface = picked[index].surface;
        double scale = std::min((cell - 8.0) / cairo_image_surface_get_width(surface), (cellHeight - 4.0) / cairo_image_surface_get_height(surface));
        cairo_save(cr);
        cairo_translate(cr, x, y);
        cairo_scale(cr, scale, scale);
        cairo_set_source_surface(cr, surface, 0, 0);
        cairo_paint(cr);
        cairo_restore(cr);
        label(cr, x, y + cellHeight + 16, 12, "Mac render: captions-" + picked[index].name + ".png", 0.3);
    }
    cairo_destroy(cr);
    cairo_surface_write_to_png(sheet, (out + "/captions-sheet.png").c_str());
    cairo_surface_destroy(sheet);
    for (auto& shot : shots)
        cairo_surface_destroy(shot.surface);

    if (failures) {
        std::printf("captions-render: %d failed\n", failures);
        return 1;
    }
    std::printf("captions-render: %zu scenes in %s, all inside their boxes\n", shots.size(), out.c_str());
    return 0;
}
