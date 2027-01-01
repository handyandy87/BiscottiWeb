#include "CaptionOverlay.h"
#include "OwnText.h"

#include <algorithm>
#include <cairo-ft.h>
#include <cairo.h>
#include <cmath>
#include <fontconfig/fontconfig.h>
#include <map>
#include <utility>

namespace BiscottiWeb {

namespace C = Present::Captions;

namespace {

std::string& language()
{
    static std::string language = "en";
    return language;
}

// The fonts fontconfig puts first for sans-serif in the console's language, each with the
// characters it has, and the Cairo faces made from them as they're needed: plain and bold.
class Fonts {
public:
    static Fonts& shared()
    {
        static Fonts fonts;
        return fonts;
    }

    // The font index for a character, the first that has it, 0 when none does.
    int fontFor(uint32_t code) const
    {
        for (size_t index = 0; index < m_charsets.size(); ++index) {
            if (m_charsets[index] && FcCharSetHasChar(m_charsets[index], code))
                return static_cast<int>(index);
        }
        return 0;
    }

    cairo_font_face_t* face(int font, bool bold)
    {
        auto key = std::make_pair(font, bold);
        auto found = m_faces.find(key);
        if (found != m_faces.end())
            return found->second;
        cairo_font_face_t* face = nullptr;
        if (m_set && font < m_set->nfont) {
            FcPattern* prepared = FcFontRenderPrepare(nullptr, m_pattern, m_set->fonts[font]);
            face = cairo_ft_font_face_create_for_pattern(prepared);
            FcPatternDestroy(prepared);
            if (bold)
                cairo_ft_font_face_set_synthesize(face, CAIRO_FT_SYNTHESIZE_BOLD);
        } else
            face = cairo_toy_font_face_create("sans-serif", CAIRO_FONT_SLANT_NORMAL, bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL);
        m_faces[key] = face;
        return face;
    }

    // Sorts the fonts again, for a language or a fontconfig setup that came after the first use.
    void load()
    {
        for (auto& [key, face] : m_faces)
            cairo_font_face_destroy(face);
        m_faces.clear();
        m_charsets.clear();
        if (m_set)
            FcFontSetDestroy(m_set);
        if (m_pattern)
            FcPatternDestroy(m_pattern);
        m_pattern = FcPatternCreate();
        FcPatternAddString(m_pattern, FC_FAMILY, reinterpret_cast<const FcChar8*>("sans-serif"));
        FcPatternAddString(m_pattern, FC_LANG, reinterpret_cast<const FcChar8*>(language().c_str()));
        FcConfigSubstitute(nullptr, m_pattern, FcMatchPattern);
        FcDefaultSubstitute(m_pattern);
        FcResult result;
        m_set = FcFontSort(nullptr, m_pattern, FcFalse, nullptr, &result);
        for (int index = 0; m_set && index < m_set->nfont; ++index) {
            FcCharSet* charset = nullptr;
            FcPatternGetCharSet(m_set->fonts[index], FC_CHARSET, 0, &charset);
            m_charsets.push_back(charset);
        }
    }

private:
    Fonts() { load(); }

    FcPattern* m_pattern { nullptr };
    FcFontSet* m_set { nullptr };
    std::vector<FcCharSet*> m_charsets;
    std::map<std::pair<int, bool>, cairo_font_face_t*> m_faces;
};

// A run's text cut where the font changes.
std::vector<std::pair<std::string, int>> byFont(const std::string& text)
{
    std::vector<std::pair<std::string, int>> parts;
    auto& fonts = Fonts::shared();
    for (size_t at = 0; at < text.size();) {
        size_t length = C::charLength(text, at);
        int font = fonts.fontFor(C::codeAt(text, at));
        if (parts.empty() || parts.back().second != font)
            parts.push_back({ "", font });
        parts.back().first.append(text, at, length);
        at += length;
    }
    return parts;
}

void setFont(cairo_t* cr, int font, const C::Style& style, double size)
{
    cairo_set_font_face(cr, Fonts::shared().face(font, style.bold));
    cairo_matrix_t matrix;
    cairo_matrix_init_scale(&matrix, size, size);
    // A slant for italic, since the console's fonts have no italic of their own.
    if (style.italic)
        matrix.xy = -0.2 * size;
    cairo_set_font_matrix(cr, &matrix);
}

cairo_t* measuring()
{
    static cairo_surface_t* scratch = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, 1, 1);
    static cairo_t* cr = cairo_create(scratch);
    return cr;
}

double measure(const std::string& text, const C::Style& style, double size)
{
    cairo_t* cr = measuring();
    double width = 0;
    for (auto& [part, font] : byFont(text)) {
        setFont(cr, font, style, size);
        cairo_text_extents_t extents;
        cairo_text_extents(cr, part.c_str(), &extents);
        width += extents.x_advance;
    }
    return width;
}

void setColor(cairo_t* cr, uint32_t rgb, double alpha)
{
    cairo_set_source_rgba(cr, (rgb >> 16 & 0xff) / 255.0, (rgb >> 8 & 0xff) / 255.0, (rgb & 0xff) / 255.0, alpha);
}

// Cairo's premultiplied BGRA in native words, as the straight RGBA a quad draws.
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

bool sameCues(const std::vector<Biscotti::MediaCue>& a, const std::vector<Biscotti::MediaCue>& b)
{
    auto same = [](double x, double y) { return x == y || (std::isnan(x) && std::isnan(y)); };
    return a.size() == b.size() && std::equal(a.begin(), a.end(), b.begin(), [&](auto& x, auto& y) {
        return x.text == y.text && same(x.line, y.line) && x.snapToLines == y.snapToLines && x.lineAlign == y.lineAlign
            && same(x.position, y.position) && x.positionAlign == y.positionAlign && x.size == y.size && x.align == y.align
            && x.vertical == y.vertical;
    });
}

} // namespace

void CaptionOverlay::setLanguage(const std::string& code)
{
    language() = code.empty() ? "en" : code;
    // The players draw their buttons, with these fonts, before the engine sets fontconfig up.
    Fonts::shared().load();
}

bool CaptionOverlay::update(const std::vector<Biscotti::MediaCue>& cues, double width, double height, double minFontSize)
{
    if (sameCues(cues, m_cues) && width == m_width && height == m_height && minFontSize == m_minFontSize)
        return false;
    bool was = !empty();
    m_cues = cues;
    m_width = width;
    m_height = height;
    m_minFontSize = minFontSize;
    m_image = { };
    auto layout = C::layOut(cues, width, height, minFontSize, measure);
    auto bounds = C::boundsOf(layout);
    if (layout.lines.empty() || bounds.width < 1 || bounds.height < 1)
        return was;
    m_x = std::floor(bounds.x);
    m_y = std::floor(bounds.y);
    int imageWidth = static_cast<int>(std::ceil(bounds.x + bounds.width) - m_x);
    int imageHeight = static_cast<int>(std::ceil(bounds.y + bounds.height) - m_y);
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, imageWidth, imageHeight);
    cairo_t* cr = cairo_create(surface);
    cairo_translate(cr, -m_x, -m_y);
    double size = layout.fontSize;
    double pad = size * C::kBoxPad;
    for (auto& line : layout.lines) {
        // The box behind the line, then each run's own background over it.
        setColor(cr, C::kBoxColor, C::kBoxAlpha);
        cairo_rectangle(cr, line.boxX, line.y, line.boxWidth, line.height);
        cairo_fill(cr);
        double x = line.x;
        for (auto& run : line.runs) {
            double runWidth = measure(run.text, run.style, size);
            if (run.style.background) {
                setColor(cr, run.style.backgroundColor, 1);
                bool first = &run == &line.runs.front();
                bool last = &run == &line.runs.back();
                cairo_rectangle(cr, x - (first ? pad : 0), line.y, runWidth + (first ? pad : 0) + (last ? pad : 0), line.height);
                cairo_fill(cr);
            }
            x += runWidth;
        }
        x = line.x;
        for (auto& run : line.runs) {
            double runX = x;
            for (auto& [part, font] : byFont(run.text)) {
                setFont(cr, font, run.style, size);
                cairo_font_extents_t extents;
                cairo_font_extents(cr, &extents);
                double baseline = line.y + (line.height - extents.ascent - extents.descent) / 2 + extents.ascent;
                setColor(cr, run.style.color, 1);
                cairo_move_to(cr, x, baseline);
                cairo_show_text(cr, part.c_str());
                cairo_text_extents_t text;
                cairo_text_extents(cr, part.c_str(), &text);
                x += text.x_advance;
            }
            if (run.style.underline) {
                setFont(cr, 0, run.style, size);
                cairo_font_extents_t extents;
                cairo_font_extents(cr, &extents);
                double baseline = line.y + (line.height - extents.ascent - extents.descent) / 2 + extents.ascent;
                double thickness = std::max(1.0, std::round(size / 16));
                setColor(cr, run.style.color, 1);
                cairo_rectangle(cr, runX, baseline + thickness, x - runX, thickness);
                cairo_fill(cr);
            }
        }
    }
    cairo_destroy(cr);
    m_image = imageOf(surface);
    cairo_surface_destroy(surface);
    return true;
}

void CaptionOverlay::emit(std::vector<Quad>& quads, double left, double top, double scaleX, double scaleY, double lift) const
{
    if (empty())
        return;
    emitImage(quads, m_image, left + m_x * scaleX, top + (m_y - lift) * scaleY, m_image.width * scaleX, m_image.height * scaleY);
}

Image CaptionOverlay::buttonImage(bool on, int width, int height)
{
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t* cr = cairo_create(surface);
    double radius = height / 5.0;
    double inset = 1.5;
    cairo_new_sub_path(cr);
    cairo_arc(cr, width - radius - inset, radius + inset, radius, -M_PI / 2, 0);
    cairo_arc(cr, width - radius - inset, height - radius - inset, radius, 0, M_PI / 2);
    cairo_arc(cr, radius + inset, height - radius - inset, radius, M_PI / 2, M_PI);
    cairo_arc(cr, radius + inset, radius + inset, radius, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
    setColor(cr, C::kBoxColor, C::kBoxAlpha);
    cairo_fill_preserve(cr);
    if (on) {
        cairo_set_source_rgba(cr, 0.9, 0.9, 0.9, 1);
        cairo_set_line_width(cr, 2);
        cairo_stroke(cr);
    } else
        cairo_new_path(cr);
    C::Style style;
    style.bold = true;
    double size = height * 0.5;
    setFont(cr, 0, style, size);
    cairo_text_extents_t text;
    const std::string label = ownText("Own_Player_CC");
    cairo_text_extents(cr, label.c_str(), &text);
    cairo_font_extents_t font;
    cairo_font_extents(cr, &font);
    double gray = on ? 1 : 0.55;
    cairo_set_source_rgba(cr, gray, gray, gray, 1);
    cairo_move_to(cr, (width - text.x_advance) / 2, (height - font.ascent - font.descent) / 2 + font.ascent);
    cairo_show_text(cr, label.c_str());
    cairo_destroy(cr);
    Image image = imageOf(surface);
    cairo_surface_destroy(surface);
    return image;
}

// Previous and next are a bar and a triangle, back and on a three-quarter turn with its arrow head
// and 10 inside, the shapes every player's buttons have.
Image CaptionOverlay::transportImage(int button, bool lit, int width, int height)
{
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t* cr = cairo_create(surface);
    double radius = height / 5.0;
    double inset = 1.5;
    cairo_new_sub_path(cr);
    cairo_arc(cr, width - radius - inset, radius + inset, radius, -M_PI / 2, 0);
    cairo_arc(cr, width - radius - inset, height - radius - inset, radius, 0, M_PI / 2);
    cairo_arc(cr, radius + inset, height - radius - inset, radius, M_PI / 2, M_PI);
    cairo_arc(cr, radius + inset, radius + inset, radius, M_PI, 3 * M_PI / 2);
    cairo_close_path(cr);
    setColor(cr, C::kBoxColor, C::kBoxAlpha);
    cairo_fill_preserve(cr);
    if (lit) {
        cairo_set_source_rgba(cr, 0.9, 0.9, 0.9, 1);
        cairo_set_line_width(cr, 2);
        cairo_stroke(cr);
    } else
        cairo_new_path(cr);
    double gray = lit ? 1 : 0.8;
    cairo_set_source_rgba(cr, gray, gray, gray, 1);
    double cx = width / 2.0;
    double cy = height / 2.0;
    double size = height * 0.55;
    if (button == 0 || button == 3) {
        // The bar on the side the step goes to, the triangle pointing there.
        double direction = button == 3 ? 1 : -1;
        double half = size / 2;
        double barWidth = std::max(2.0, size / 7);
        cairo_move_to(cr, cx - direction * half, cy - half);
        cairo_line_to(cr, cx + direction * (half - barWidth), cy);
        cairo_line_to(cr, cx - direction * half, cy + half);
        cairo_close_path(cr);
        cairo_fill(cr);
        double barX = direction > 0 ? cx + half - barWidth : cx - half;
        cairo_rectangle(cr, barX, cy - half, barWidth, size);
        cairo_fill(cr);
    } else {
        // Back turns the other way round from on, each ending in its arrow head at the top.
        bool forward = button == 2;
        double ring = size / 2 + 2;
        double line = std::max(1.5, size / 10);
        cairo_set_line_width(cr, line);
        double gapAngle = M_PI / 3;
        double top = -M_PI / 2;
        if (forward)
            cairo_arc(cr, cx, cy, ring, top + gapAngle / 2, top - gapAngle / 2 + 2 * M_PI);
        else
            cairo_arc_negative(cr, cx, cy, ring, top - gapAngle / 2, top + gapAngle / 2 - 2 * M_PI);
        cairo_stroke(cr);
        double endAngle = forward ? top - gapAngle / 2 : top + gapAngle / 2;
        double ex = cx + ring * std::cos(endAngle);
        double ey = cy + ring * std::sin(endAngle);
        double head = line * 2.2;
        double pointX = ex + (forward ? head : -head);
        cairo_move_to(cr, pointX, ey);
        cairo_line_to(cr, ex, ey - head);
        cairo_line_to(cr, ex, ey + head);
        cairo_close_path(cr);
        cairo_fill(cr);
        C::Style style;
        style.bold = true;
        setFont(cr, 0, style, size * 0.5);
        cairo_text_extents_t text;
        cairo_text_extents(cr, "10", &text);
        cairo_font_extents_t font;
        cairo_font_extents(cr, &font);
        cairo_move_to(cr, cx - text.x_advance / 2, cy - (font.ascent + font.descent) / 2 + font.ascent);
        cairo_show_text(cr, "10");
    }
    cairo_destroy(cr);
    Image image = imageOf(surface);
    cairo_surface_destroy(surface);
    return image;
}

// Eight teeth round a ring with a hole, the shape every player's settings button has.
Image CaptionOverlay::gearImage(int width, int height, uint32_t color, double alpha)
{
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t* cr = cairo_create(surface);
    double cx = width / 2.0;
    double cy = height / 2.0;
    double outer = std::min(width, height) / 2.0 - 1;
    double inner = outer * 0.72;
    constexpr int kTeeth = 8;
    for (int tooth = 0; tooth < kTeeth * 2; ++tooth) {
        double radius = tooth % 2 ? inner : outer;
        double from = (tooth - 0.5) * M_PI / kTeeth;
        double to = (tooth + 0.5) * M_PI / kTeeth;
        cairo_arc(cr, cx, cy, radius, from, to);
    }
    cairo_close_path(cr);
    cairo_new_sub_path(cr);
    cairo_arc_negative(cr, cx, cy, outer * 0.32, 2 * M_PI, 0);
    cairo_close_path(cr);
    setColor(cr, color, alpha);
    cairo_set_fill_rule(cr, CAIRO_FILL_RULE_EVEN_ODD);
    cairo_fill(cr);
    cairo_destroy(cr);
    Image image = imageOf(surface);
    cairo_surface_destroy(surface);
    return image;
}

Image exitFullscreenImage(const Image& enter)
{
    Image out = enter;
    out.serial = newImageSerial();
    // The frame is a twelfth of the picture thick, Skin.dat's 4 pixels of 48.
    int inset = std::max(1, enter.width / 12);
    int left = inset, top = inset;
    int right = enter.width - inset, bottom = enter.height - inset;
    int midX = (left + right) / 2, midY = (top + bottom) / 2;
    auto copy = [&](int x, int y, int fromX, int fromY) {
        for (int channel = 0; channel < 4; ++channel)
            out.rgba[(static_cast<size_t>(y) * out.width + x) * 4 + channel] = enter.rgba[(static_cast<size_t>(fromY) * enter.width + fromX) * 4 + channel];
    };
    for (int y = top; y < bottom; ++y) {
        int y0 = y < midY ? top : midY;
        int y1 = y < midY ? midY : bottom;
        for (int x = left; x < right; ++x) {
            int x0 = x < midX ? left : midX;
            int x1 = x < midX ? midX : right;
            copy(x, y, x0 + x1 - 1 - x, y0 + y1 - 1 - y);
        }
    }
    return out;
}

void emitImage(std::vector<Quad>& quads, const Image& image, double x, double y, double width, double height)
{
    Quad quad;
    quad.image = &image;
    float x0 = static_cast<float>(x), y0 = static_cast<float>(y);
    float x1 = static_cast<float>(x + width), y1 = static_cast<float>(y + height);
    const float xs[4] = { x0, x1, x0, x1 };
    const float ys[4] = { y0, y0, y1, y1 };
    const float us[4] = { 0, 1, 0, 1 };
    const float vs[4] = { 0, 0, 1, 1 };
    for (int corner = 0; corner < 4; ++corner) {
        quad.x[corner] = xs[corner];
        quad.y[corner] = ys[corner];
        quad.u[corner] = us[corner];
        quad.v[corner] = vs[corner];
        for (int channel = 0; channel < 4; ++channel)
            quad.color[corner][channel] = 1;
    }
    for (int channel = 0; channel < 4; ++channel)
        quad.white[channel] = 1;
    quads.push_back(quad);
}

} // namespace BiscottiWeb
