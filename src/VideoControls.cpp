#include "VideoControls.h"

#include "Browser.h"
#include "CanvasMpInline.h"
#include "LoadingIcon.h"
#include "Layer.h"
#include "PlayerMenu.h"

#include <algorithm>
#include <array>
#include <cairo.h>
#include <cmath>
#include <cstring>

namespace BiscottiWeb {

namespace MC = Present::MediaControls;

namespace {

// Skin.dat's state groups for the media controls, in VideoControls' Art order.
constexpr uint32_t kSkinGroups[] = { 1, 2, 3, 11, 15 };

// The player's speaker picture takes 150/1280 of the frame across and 150/720 down, as it does in
// the player's own 1280x720 frame.
constexpr double kAudioOnlyWidth = 150.0 / 1280;
constexpr double kAudioOnlyHeight = 150.0 / 720;
// CanvasMpInline's canvas, which N_ScaleCtrl scales to the video's width.
constexpr double kPauseMarkWidth = 854;

// The times' text, MediaControls.css's Arial at 87% white.
constexpr const char* kTimeFont = "Arial";
constexpr double kTimeAlpha = 0.87;
constexpr double kPanelAlpha = 0.5;
// The smallest caption font, in CSS pixels.
constexpr double kMinCaptionSize = 16;
// The settings gear: drawn this big, in Skin.dat's white at its alpha, over this share of its button.
constexpr int kGearArtSize = 48;
constexpr uint32_t kGearColor = 0xffffff;
constexpr double kGearAlpha = 207.0 / 255;
constexpr double kGearShare = 0.6;
constexpr double kBorderAlpha = 0.35;
constexpr double kBorderGray = 230.0 / 255;

uint32_t readBig(const uint8_t* at)
{
    return uint32_t(at[0]) << 24 | uint32_t(at[1]) << 16 | uint32_t(at[2]) << 8 | at[3];
}

// A picture of Skin.dat's, premultiplied ARGB rows, as straight RGBA.
Image skinImage(const uint8_t* pixels, int width, int height)
{
    Image image;
    image.width = width;
    image.height = height;
    image.serial = newImageSerial();
    image.rgba.resize(static_cast<size_t>(width) * height * 4);
    for (size_t at = 0; at < image.rgba.size(); at += 4) {
        uint8_t a = pixels[at];
        for (int channel = 0; channel < 3; ++channel) {
            int value = pixels[at + 1 + channel];
            image.rgba[at + channel] = a ? static_cast<uint8_t>(std::min(255, value * 255 / a)) : 0;
        }
        image.rgba[at + 3] = a;
    }
    return image;
}

// A GTX file's first texture, its GX2Texture block's surface and the image block after it.
bool gtxSurface(const std::vector<uint8_t>& bytes, Present::LayerSurface& surface)
{
    if (bytes.size() < 32 || memcmp(bytes.data(), "Gfx2", 4))
        return false;
    size_t at = readBig(bytes.data() + 4);
    bool header = false;
    while (at + 32 <= bytes.size() && !memcmp(bytes.data() + at, "BLK{", 4)) {
        uint32_t size = readBig(bytes.data() + at + 4);
        uint32_t type = readBig(bytes.data() + at + 16);
        uint32_t dataSize = readBig(bytes.data() + at + 20);
        const uint8_t* data = bytes.data() + at + size;
        if (at + size + dataSize > bytes.size())
            return false;
        // 0x0b is the texture's header and 0x0c its image in version 7 files.
        if (type == 0x0b && dataSize >= 0x9c) {
            surface.width = static_cast<int>(readBig(data + 0x04));
            surface.height = static_cast<int>(readBig(data + 0x08));
            surface.format = static_cast<GX2SurfaceFormat>(readBig(data + 0x14));
            surface.tileMode = static_cast<GX2TileMode>(readBig(data + 0x30));
            surface.swizzle = readBig(data + 0x34);
            surface.compMap = readBig(data + 0x84);
            header = true;
        } else if (type == 0x0c && header) {
            surface.image = data;
            surface.imageSize = dataSize;
            return true;
        }
        at += size + dataSize;
    }
    return false;
}

// Where view pixels land on a screen.
struct Mapping {
    double x0, y0, sx, sy;
    double x(double view) const { return x0 + view * sx; }
    double y(double view) const { return y0 + view * sy; }
};

void addQuad(std::vector<Quad>& quads, const Mapping& mapping, const MC::Box& box, const Image* image, int texture,
    float red, float green, float blue, float alpha)
{
    Quad quad;
    quad.image = image;
    quad.texture = texture;
    float left = static_cast<float>(mapping.x(box.x));
    float right = static_cast<float>(mapping.x(box.x + box.width));
    float top = static_cast<float>(mapping.y(box.y));
    float bottom = static_cast<float>(mapping.y(box.y + box.height));
    const float xs[4] = { left, right, left, right };
    const float ys[4] = { top, top, bottom, bottom };
    const float us[4] = { 0, 1, 0, 1 };
    const float vs[4] = { 0, 0, 1, 1 };
    for (int corner = 0; corner < 4; ++corner) {
        quad.x[corner] = xs[corner];
        quad.y[corner] = ys[corner];
        quad.u[corner] = us[corner];
        quad.v[corner] = vs[corner];
        quad.color[corner][0] = red;
        quad.color[corner][1] = green;
        quad.color[corner][2] = blue;
        quad.color[corner][3] = alpha;
    }
    for (int channel = 0; channel < 4; ++channel)
        quad.white[channel] = 1;
    quads.push_back(quad);
}

// A picture Skin.dat didn't have draws as a flat light box, so the control still shows where it is.
void addImage(std::vector<Quad>& quads, const Mapping& mapping, const MC::Box& box, const Image& image, float alpha)
{
    if (box.empty())
        return;
    if (image.width > 0)
        addQuad(quads, mapping, box, &image, -1, 1, 1, 1, alpha);
    else
        addQuad(quads, mapping, box, nullptr, -1, 0.85f, 0.85f, 0.85f, alpha * 0.5f);
}

void roundedRect(cairo_t* cr, double x, double y, double width, double height, double radius)
{
    radius = std::min({ radius, width / 2, height / 2 });
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + width - radius, y + radius, radius, -M_PI / 2, 0);
    cairo_arc(cr, x + width - radius, y + height - radius, radius, 0, M_PI / 2);
    cairo_arc(cr, x + radius, y + height - radius, radius, M_PI / 2, M_PI);
    cairo_arc(cr, x + radius, y + radius, radius, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
}

void setColor(cairo_t* cr, uint32_t rgb)
{
    cairo_set_source_rgb(cr, (rgb >> 16 & 0xff) / 255.0, (rgb >> 8 & 0xff) / 255.0, (rgb & 0xff) / 255.0);
}

// A Cairo surface's premultiplied BGRA, as the straight RGBA a quad draws.
Image imageOf(cairo_surface_t* surface)
{
    cairo_surface_flush(surface);
    Image image;
    image.width = cairo_image_surface_get_width(surface);
    image.height = cairo_image_surface_get_height(surface);
    image.serial = newImageSerial();
    image.rgba.resize(static_cast<size_t>(image.width) * image.height * 4);
    const uint8_t* data = cairo_image_surface_get_data(surface);
    int stride = cairo_image_surface_get_stride(surface);
    for (int y = 0; y < image.height; ++y) {
        const uint32_t* row = reinterpret_cast<const uint32_t*>(data + y * stride);
        uint8_t* out = image.rgba.data() + static_cast<size_t>(y) * image.width * 4;
        for (int x = 0; x < image.width; ++x) {
            uint32_t pixel = row[x];
            uint8_t a = pixel >> 24;
            uint8_t rgb[3] = { static_cast<uint8_t>(pixel >> 16), static_cast<uint8_t>(pixel >> 8), static_cast<uint8_t>(pixel) };
            for (int channel = 0; channel < 3; ++channel)
                out[x * 4 + channel] = a ? static_cast<uint8_t>(std::min(255, rgb[channel] * 255 / a)) : 0;
            out[x * 4 + 3] = a;
        }
    }
    return image;
}

// How wide a time is in the times' font at the style sheet's size, in CSS pixels.
double timeWidth(const std::string& text)
{
    static cairo_surface_t* scratch = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);
    cairo_t* cr = cairo_create(scratch);
    cairo_select_font_face(cr, kTimeFont, CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, MC::kTimeFontSize);
    cairo_text_extents_t extents;
    cairo_text_extents(cr, text.c_str(), &extents);
    cairo_destroy(cr);
    return extents.x_advance;
}

Image timeImage(const std::string& text, const MC::Box& box, double scale)
{
    int width = std::max(1, static_cast<int>(std::ceil(box.width)));
    int height = std::max(1, static_cast<int>(std::ceil(box.height)));
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t* cr = cairo_create(surface);
    cairo_select_font_face(cr, kTimeFont, CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, MC::kTimeFontSize * scale);
    cairo_font_extents_t font;
    cairo_font_extents(cr, &font);
    // The line is as tall as the panel, with the text in the middle of it.
    cairo_move_to(cr, 0, (height - font.ascent - font.descent) / 2 + font.ascent);
    cairo_set_source_rgba(cr, 1, 1, 1, kTimeAlpha);
    cairo_show_text(cr, text.c_str());
    cairo_destroy(cr);
    Image image = imageOf(surface);
    cairo_surface_destroy(surface);
    return image;
}

// The timeline as the theme paints it, with the slider's border over it.
Image timelineImage(const MC::Layout& layout)
{
    const MC::Box& box = layout.timeline;
    int width = std::max(1, static_cast<int>(std::ceil(box.width)));
    int height = std::max(1, static_cast<int>(std::ceil(box.height)));
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t* cr = cairo_create(surface);
    double radius = box.height / 2;
    roundedRect(cr, 0, 0, box.width, box.height, radius);
    setColor(cr, MC::kTrackColor);
    cairo_fill(cr);
    if (!layout.played.empty()) {
        roundedRect(cr, 0, 0, layout.played.width, box.height, radius);
        setColor(cr, MC::kPlayedColor);
        cairo_fill(cr);
    }
    if (!layout.buffered.empty()) {
        roundedRect(cr, layout.buffered.x - box.x, 0, layout.buffered.width, box.height, radius);
        setColor(cr, MC::kBufferedColor);
        cairo_fill(cr);
    }
    double line = MC::kTimelineBorder * layout.scale;
    roundedRect(cr, line / 2, line / 2, box.width - line, box.height - line, MC::kTimelineRadius * layout.scale);
    cairo_set_source_rgba(cr, kBorderGray, kBorderGray, kBorderGray, kBorderAlpha);
    cairo_set_line_width(cr, line);
    cairo_stroke(cr);
    cairo_destroy(cr);
    Image image = imageOf(surface);
    cairo_surface_destroy(surface);
    return image;
}

} // namespace

struct VideoControls::Entry {
    MC::Controls controls;
    MC::Layout layout;
    // What the times and the thumb show, taken at the progress tick while it plays.
    std::string currentTime;
    std::string duration;
    double fraction { 0 };
    double buffered { 0 };
    double shownAt { -1 };

    // What the last draw showed, to tell what changed.
    struct Look {
        bool drawn { false };
        double opacity { 0 };
        bool overlay { false };
        int overlayArt { 0 };
        bool pause { false };
        int playArt { 0 };
        int fullscreenArt { 0 };
        // CC in the bar, and whether a track shows.
        bool cc { false };
        bool ccOn { false };
        bool menu { false };
        // The fullscreen button leaves the page's own fullscreen.
        bool exit { false };
        int thumbArt { 0 };
        bool timeline { false };
        bool audioOnly { false };
        std::string currentTime;
        std::string duration;
        double fraction { 0 };
        double buffered { 0 };
        double x { 0 }, y { 0 }, width { 0 }, height { 0 }, scale { 0 };
        // CanvasMpInline's Pause frame, -1 for none.
        int pauseMark { -1 };
        // The spinner's animation and frame, Hidden for none.
        MC::Spinner spinner;
        bool operator==(const Look&) const = default;
    } look;

    // The cues showing now, drawn under the controls.
    CaptionOverlay captions;
    // The caption track count and CC last logged, -1 before the first line.
    int loggedTracks { -1 };
    bool loggedCc { false };
    Image currentTimeImage;
    Image durationImage;
    Image timelineImage;
    std::string currentTimeDrawn;
    std::string durationDrawn;
    double textScale { 0 };
    // The timeline's width and height and where its fills end, as last drawn.
    std::array<double, 5> timelineDrawn { };
};

VideoControls::VideoControls()
    : m_pauseMark(std::make_unique<Scene>(browser_ui::CanvasMpInline::kLayout))
    , m_inlineSpinner(std::make_unique<Scene>(browser_ui::CanvasMpInline::kLayout))
{
    for (int on = 0; on < 2; ++on)
        m_ccArt[on] = CaptionOverlay::buttonImage(on, kCcArtWidth, kCcArtHeight);
    m_gearArt = CaptionOverlay::gearImage(kGearArtSize, kGearArtSize, kGearColor, kGearAlpha);
}
VideoControls::~VideoControls() = default;

void VideoControls::load(const std::vector<uint8_t>& bytes, const std::string& skinFrom, const Present::Asset* audioOnly, ScreenLayer& layer)
{
    int pictures = 0;
    if (!bytes.empty()) {
        // Entries of five kinds follow each other with no index; the media ones are state pictures,
        // kind 4: group, state, width, height, 8 slice values, then premultiplied ARGB.
        size_t at = 0;
        while (at + 4 <= bytes.size()) {
            uint32_t kind = readBig(bytes.data() + at);
            if (kind == 0 && at + 48 <= bytes.size())
                at += 48 + size_t(readBig(bytes.data() + at + 8)) * readBig(bytes.data() + at + 12) * 4;
            else if (kind == 1 || kind == 2)
                at += 12;
            else if (kind == 3) {
                size_t end = at + 4;
                while (end < bytes.size() && bytes[end])
                    ++end;
                if (end + 9 > bytes.size())
                    break;
                at = end + 9 + size_t(readBig(bytes.data() + end + 1)) * readBig(bytes.data() + end + 5) * 4;
            } else if (kind == 4 && at + 52 <= bytes.size()) {
                uint32_t group = readBig(bytes.data() + at + 4);
                uint32_t state = readBig(bytes.data() + at + 8);
                int width = static_cast<int>(readBig(bytes.data() + at + 12));
                int height = static_cast<int>(readBig(bytes.data() + at + 16));
                size_t size = size_t(width) * height * 4;
                if (at + 52 + size > bytes.size())
                    break;
                for (int art = 0; art < ArtCount; ++art) {
                    if (kSkinGroups[art] == group && state < 4) {
                        m_art[art][state] = skinImage(bytes.data() + at + 52, width, height);
                        ++pictures;
                    }
                }
                at += 52 + size;
            } else
                break;
        }
    }
    for (int state = 0; state < 4; ++state)
        m_exitArt[state] = exitFullscreenImage(m_art[Fullscreen][state]);
    Present::LayerSurface surface;
    if (audioOnly && gtxSurface(audioOnly->bytes, surface))
        m_audioOnly = layer.addSurface(surface);
    logLine("media: the video controls' %d pictures from %s%s, the speaker picture %s", pictures, skinFrom.c_str(),
        pictures ? "" : ", so flat boxes", m_audioOnly >= 0 ? "read" : "missing, so none");
}

bool VideoControls::update(const std::vector<Biscotti::MediaElement>& elements, double scale, double now)
{
    bool changed = scale != m_scale;
    m_scale = scale;
    for (auto at = m_entries.begin(); at != m_entries.end();) {
        bool there = std::any_of(elements.begin(), elements.end(), [&](auto& element) { return element.id == at->first; });
        if (there)
            ++at;
        else {
            if (at->first == m_touched)
                m_touched = 0;
            if (at->second->controls.started())
                m_away.remember(at->first);
            at = m_entries.erase(at);
            changed = true;
        }
    }
    for (auto& element : elements) {
        // An <audio> is hidden in the page, as the stock browser has it, unless it asks for controls.
        if (!element.video && !(element.controls && m_audioBars))
            continue;
        auto& entry = m_entries[element.id];
        bool fresh = !entry;
        if (fresh)
            entry = std::make_unique<Entry>();
        auto& controls = entry->controls;
        if (element.video && (fresh || controls.element().paused) && !element.paused)
            m_playStarts.push_back(element.id);
        controls.update(element, now);
        if (fresh && m_away.take(element.id)) {
            controls.carryOn(now);
            logLine("media: element %llu is back with its page, its controls up as it left them, %s", static_cast<unsigned long long>(element.id),
                MC::timelineShown(element) ? "times shown" : "no duration yet, times once it loads");
        }
        controls.setCaptionsButton(m_captions);
        controls.setMenuButton(m_menu && PlayerMenu::hasRows(element));
        if (element.video && (element.captionTracks != entry->loggedTracks || controls.captionsButton() != entry->loggedCc)) {
            entry->loggedTracks = element.captionTracks;
            entry->loggedCc = controls.captionsButton();
            logLine("media: element %llu has %d caption tracks, %s", static_cast<unsigned long long>(element.id), element.captionTracks,
                entry->loggedCc ? "CC in its bar" : element.captionTracks ? "no CC, BISCOTTI_WEB_CAPTIONS=0" : "so no CC");
        }

        // The times and the thumb move with the playback progress tick, and at once for anything
        // else.
        bool ticking = MC::playing(element) && !controls.dragging();
        if (!ticking || entry->shownAt < 0 || now - entry->shownAt >= MC::kProgressInterval) {
            entry->shownAt = now;
            entry->currentTime = MC::currentTimeText(element);
            entry->duration = MC::durationText(element);
            entry->fraction = controls.fraction();
            entry->buffered = controls.bufferedFraction();
        }
        if (controls.dragging())
            entry->fraction = controls.fraction();

        Entry::Look look;
        look.drawn = controls.drawn();
        look.audioOnly = MC::audioOnly(element) && !MC::boxOf(element).empty();
        if (look.drawn) {
            look.opacity = controls.panelOpacity();
            look.overlay = controls.overlayPlay();
            look.overlayArt = static_cast<int>(controls.art(MC::Part::OverlayPlay));
            look.pause = controls.showsPause();
            look.playArt = static_cast<int>(controls.art(MC::Part::PlayPause));
            look.fullscreenArt = static_cast<int>(controls.art(MC::Part::Fullscreen));
            look.cc = controls.captionsButton();
            look.ccOn = element.captionTrack >= 0;
            look.menu = controls.menuButton();
            look.exit = element.fullscreen;
            look.thumbArt = static_cast<int>(controls.art(MC::Part::Timeline));
            look.timeline = controls.timeline();
            if (look.opacity > 0) {
                look.currentTime = entry->currentTime;
                look.duration = entry->duration;
                look.fraction = entry->fraction;
                look.buffered = entry->buffered;
            }
        }
        // The cues showing now, the font never under 16 CSS pixels.
        const std::vector<Biscotti::MediaCue> none;
        auto& cues = m_captions && element.video ? element.cues : none;
        if (entry->captions.update(cues, element.box.width, element.box.height, kMinCaptionSize * scale))
            changed = true;
        look.pauseMark = controls.pauseMarkFrame(now);
        if (m_inlineSpinnerOn && element.video)
            look.spinner = controls.spinner(now);
        // One line for each time it comes in, starts Out and goes.
        auto kind = [](MC::Spinner::Phase phase) { return phase == MC::Spinner::Phase::Loop ? MC::Spinner::Phase::In : phase; };
        if (kind(look.spinner.phase) != kind(entry->look.spinner.phase)) {
            static const char* const phases[] = { "gone", "in", "in", "out" };
            logLine("media: element %llu spinner %s, %s", static_cast<unsigned long long>(element.id), phases[static_cast<int>(look.spinner.phase)],
                MC::name(controls.state()));
        }
        look.x = element.box.x;
        look.y = element.box.y;
        look.width = element.box.width;
        look.height = element.box.height;
        look.scale = scale;
        if (!(look == entry->look)) {
            entry->look = look;
            render(*entry);
            changed = true;
        }
    }
    return changed;
}

void VideoControls::render(Entry& entry)
{
    double scale = m_scale;
    entry.layout = MC::layOut(MC::boxOf(entry.controls.element()), scale, entry.controls.timeline(), timeWidth(entry.currentTime),
        timeWidth(entry.duration), entry.fraction, entry.buffered, !entry.controls.audioBar(), entry.controls.captionsButton(),
        entry.controls.menuButton());
    if (!entry.look.drawn || entry.look.opacity <= 0 || !entry.layout.timelineShown)
        return;
    if (entry.currentTime != entry.currentTimeDrawn || scale != entry.textScale) {
        entry.currentTimeImage = timeImage(entry.currentTime, entry.layout.currentTime, scale);
        entry.currentTimeDrawn = entry.currentTime;
    }
    if (entry.duration != entry.durationDrawn || scale != entry.textScale) {
        entry.durationImage = timeImage(entry.duration, entry.layout.duration, scale);
        entry.durationDrawn = entry.duration;
    }
    entry.textScale = scale;
    const auto& layout = entry.layout;
    std::array<double, 5> timeline { layout.timeline.width, layout.timeline.height, layout.played.width,
        layout.buffered.x - layout.timeline.x, layout.buffered.width };
    if (timeline != entry.timelineDrawn || entry.timelineImage.width == 0) {
        entry.timelineImage = timelineImage(layout);
        entry.timelineDrawn = timeline;
    }
}

void VideoControls::emit(std::vector<Quad>& quads, const Present::Rect& pageRect, int viewWidth, int viewHeight) const
{
    if (pageRect.width <= 0 || pageRect.height <= 0 || viewWidth <= 0 || viewHeight <= 0)
        return;
    Mapping mapping { double(pageRect.x), double(pageRect.y), double(pageRect.width) / viewWidth, double(pageRect.height) / viewHeight };
    for (auto& [id, entry] : m_entries) {
        const auto& look = entry->look;
        const auto& layout = entry->layout;
        MC::Box box = MC::boxOf(entry->controls.element());
        // The cues lift clear of the panel while it shows.
        double lift = 0;
        if (look.drawn && look.opacity > 0 && !layout.panel.empty())
            lift = Present::Captions::liftFor(entry->captions.y() + entry->captions.height(), layout.panel.y - box.y);
        entry->captions.emit(quads, mapping.x(box.x), mapping.y(box.y), mapping.sx, mapping.sy, lift);
        if (look.audioOnly && m_audioOnly >= 0) {
            double width = box.width * kAudioOnlyWidth;
            double height = box.height * kAudioOnlyHeight;
            addQuad(quads, mapping, { box.x + (box.width - width) / 2, box.y + (box.height - height) / 2, width, height }, nullptr,
                m_audioOnly, 1, 1, 1, 1);
        }
        if (!look.drawn)
            continue;
        if (look.opacity > 0) {
            float alpha = static_cast<float>(look.opacity);
            addQuad(quads, mapping, layout.panel, nullptr, -1, 0, 0, 0, static_cast<float>(kPanelAlpha) * alpha);
            addImage(quads, mapping, layout.playPause, m_art[look.pause ? Pause : Play][look.playArt], alpha);
            if (layout.timelineShown) {
                addImage(quads, mapping, layout.currentTime, entry->currentTimeImage, alpha);
                addImage(quads, mapping, layout.timeline, entry->timelineImage, alpha);
                addImage(quads, mapping, layout.duration, entry->durationImage, alpha);
                addImage(quads, mapping, layout.thumb, m_art[Thumb][look.thumbArt], alpha);
            }
            if (layout.fullscreenShown)
                addImage(quads, mapping, layout.fullscreen, (look.exit ? m_exitArt : m_art[Fullscreen])[look.fullscreenArt], alpha);
            // The gear at Skin.dat's icon size, kGearShare of the button.
            if (layout.menuShown) {
                MC::Box gear = layout.menu;
                double side = std::min(gear.width, gear.height) * kGearShare;
                addImage(quads, mapping, { gear.x + (gear.width - side) / 2, gear.y + (gear.height - side) / 2, side, side }, m_gearArt, alpha);
            }
            // The full-screen player's CC picture, its 72 by 40 shape fit to the button's width.
            if (layout.captionsShown) {
                MC::Box cc = layout.captions;
                double height = cc.width * kCcArtHeight / kCcArtWidth;
                addImage(quads, mapping, { cc.x, cc.y + (cc.height - height) / 2, cc.width, height }, m_ccArt[look.ccOn], alpha);
            }
        }
        if (look.overlay)
            addImage(quads, mapping, layout.overlayPlay, m_art[OverlayPlay][look.overlayArt], 1);
    }
    // The pause mark and the spinner sit at the video's middle, CanvasMpInline scaled by the video's
    // width over 854.
    namespace P = browser_ui::CanvasMpInline;
    auto place = [&](Scene& scene, const MC::Box& box, std::vector<Quad>& out) {
        float x = static_cast<float>(mapping.x(box.x + box.width / 2));
        float y = static_cast<float>(mapping.y(box.y + box.height / 2));
        float scale = static_cast<float>(box.width * mapping.sx / kPauseMarkWidth);
        size_t first = out.size();
        scene.emit(out, x, y);
        for (size_t index = first; index < out.size(); ++index) {
            for (int corner = 0; corner < 4; ++corner) {
                out[index].x[corner] = x + (out[index].x[corner] - x) * scale;
                out[index].y[corner] = y + (out[index].y[corner] - y) * scale;
            }
        }
    };
    for (auto& [id, entry] : m_entries) {
        const auto& look = entry->look;
        MC::Box box = MC::boxOf(entry->controls.element());
        if (box.empty())
            continue;
        if (look.spinner.phase != MC::Spinner::Phase::Hidden) {
            namespace L = browser_ui::LoadingIcon;
            m_inlineSpinner->reset();
            m_inlineSpinner->setVisible(P::N_Pause, false);
            if (Scene* icon = m_inlineSpinner->part(P::L_WaitIcon)) {
                float frame = static_cast<float>(look.spinner.frame);
                switch (look.spinner.phase) {
                case MC::Spinner::Phase::In:
                    icon->animate(L::Anim_In, frame);
                    break;
                case MC::Spinner::Phase::Loop:
                    icon->animate(L::Anim_In);
                    icon->animate(L::Anim_Default, frame);
                    break;
                case MC::Spinner::Phase::Out:
                    icon->animate(L::Anim_Out, frame);
                    break;
                case MC::Spinner::Phase::Hidden:
                    break;
                }
            }
            place(*m_inlineSpinner, box, quads);
        }
        if (look.pauseMark >= 0) {
            m_pauseMark->reset();
            m_pauseMark->setVisible(P::L_WaitIcon, false);
            m_pauseMark->animate(P::Anim_Pause, static_cast<float>(look.pauseMark));
            place(*m_pauseMark, box, quads);
        }
    }
}

MC::Spinner VideoControls::spinner(uint64_t id, double now) const
{
    auto found = m_entries.find(id);
    return found != m_entries.end() ? found->second->controls.spinner(now) : MC::Spinner { };
}

MC::TvNotice VideoControls::tvNotice(uint64_t id) const
{
    auto found = m_entries.find(id);
    return found != m_entries.end() ? found->second->controls.tvNotice() : MC::TvNotice::None;
}

void VideoControls::leftFullscreen(uint64_t id, double now, Biscotti::MediaInput from)
{
    auto found = m_entries.find(id);
    if (found != m_entries.end())
        found->second->controls.leftFullscreen(now, from);
}

VideoControls::Entry* VideoControls::entryAt(double x, double y)
{
    // The newest element on top, as the page lays later ones over earlier ones.
    for (auto at = m_entries.rbegin(); at != m_entries.rend(); ++at) {
        if (at->second->look.drawn && at->second->layout.root.contains(x, y))
            return at->second.get();
    }
    return nullptr;
}

bool VideoControls::press(double x, double y, double now)
{
    Entry* entry = entryAt(x, y);
    // The pointer leaves every other element.
    for (auto& [id, other] : m_entries) {
        if (other.get() != entry)
            other->controls.pointer(other->layout, x, y);
    }
    if (!entry) {
        m_touched = 0;
        return false;
    }
    m_touched = entry->controls.element().id;
    MC::Part part = entry->controls.press(entry->layout, x, y, now);
    m_touchedPart = MC::name(part);
    return part != MC::Part::None && part != MC::Part::Root;
}

void VideoControls::drag(double x, double y)
{
    auto found = m_entries.find(m_touched);
    if (found != m_entries.end())
        found->second->controls.drag(found->second->layout, x, y);
}

void VideoControls::release(double x, double y)
{
    auto found = m_entries.find(m_touched);
    if (found != m_entries.end())
        found->second->controls.release(found->second->layout, x, y);
    m_touched = 0;
}

int VideoControls::send(Biscotti::Tab& tab, const std::function<void(const Biscotti::MediaElement&, int track)>& captionsPicked)
{
    int error = 0;
    for (auto& [id, entry] : m_entries) {
        auto& controls = entry->controls;
        // The engine logs each command it runs, so only one that finds no element is logged here.
        for (auto& out : controls.takeCommands()) {
            if (out.command == Biscotti::MediaCommand::Captions && captionsPicked)
                captionsPicked(controls.element(), static_cast<int>(out.seconds));
            if (tab.mediaCommand(id, out.command, out.seconds, out.from))
                continue;
            logLine("media: controls %s element %llu, gone", commandName(out.command), static_cast<unsigned long long>(id));
        }
        if (controls.takeFullscreenRequest())
            m_fullscreenRequest = id;
        auto ask = controls.takeMenuRequest();
        if (ask != MC::Controls::MenuAsk::None)
            m_menuRequest = { id, ask };
        if (int code = controls.takeError()) {
            logError("media: element %llu failed, error %d, dialog 112-%04d", static_cast<unsigned long long>(id), controls.element().error, code);
            error = code;
        }
    }
    return error;
}

} // namespace BiscottiWeb
