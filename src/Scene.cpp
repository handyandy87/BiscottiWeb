// Scene.h's quads: each pane placed from its parent's origin point through its own position,
// rotation and scale, and turned into quads the way the kit's spec draws it, with texture
// transforms and window pieces worked out into each corner's texture coordinates.

#include "Scene.h"

#include "BitmapText.h"
#include "LayoutList.h"
#include "Messages.h"
#include "Panes.h"
#include "TextBlock.h"
#include "TextMeasure.h"
#include "TextShadow.h"

#include <algorithm>
#include <cairo.h>
#include <cmath>
#include <cstring>

namespace BiscottiWeb {

namespace {

using browser_ui::Prop;

unsigned long g_textRasters = 0;
int g_textHolds = 0;
bool g_textHoldEnabled = true;

// Parts inside parts, as deep as the kit's previews go.
constexpr int kMaxPartDepth = 8;
constexpr float kPi = 3.14159265358979323846f;

// A disabled button's fill is its first map's shape in the color of a second map, InvalidGrad, which
// runs from 202 to 212 gray. A quad has one texture, so its white takes the gray's middle instead.
constexpr float kInvalidGray = 208.0f / 255.0f;

void foldInvalidGrad(const browser_ui::Material& material, float white[4])
{
    if (material.mapCount < 2)
        return;
    int texture = material.maps[1].texture;
    if (texture < 0 || texture >= browser_ui::TextureCount || !strstr(browser_ui::kTextures[texture].file, "InvalidGrad"))
        return;
    for (int channel = 0; channel < 3; ++channel)
        white[channel] *= kInvalidGray;
}

// A quad's corners: left top, right top, left bottom, right bottom.
constexpr float kCornerX[4] = { 0, 1, 0, 1 };
constexpr float kCornerY[4] = { 0, 0, 1, 1 };

// Python's round, halves to even, which the kit's previews place panes with.
int roundEven(float value)
{
    return static_cast<int>(std::nearbyint(value));
}

float valueAt(const browser_ui::Layout& layout, const browser_ui::Track& track, float frame)
{
    const browser_ui::Key* keys = layout.keys + track.firstKey;
    if (frame <= keys[0].frame)
        return keys[0].value;
    for (int index = 0; index + 1 < track.keyCount; ++index) {
        const auto& from = keys[index];
        const auto& to = keys[index + 1];
        if (frame < from.frame || frame >= to.frame)
            continue;
        if (track.curve == browser_ui::Curve::Step)
            return from.value;
        float t = (frame - from.frame) / (to.frame - from.frame);
        float d = to.frame - from.frame;
        return (2 * t * t * t - 3 * t * t + 1) * from.value + (t * t * t - 2 * t * t + t) * d * from.slope
            + (-2 * t * t * t + 3 * t * t) * to.value + (t * t * t - t * t) * d * to.slope;
    }
    return keys[track.keyCount - 1].value;
}

// The four corner colors blended at x, y across their rect, both 0 to 1.
void cornerBlend(const float colors[4][4], float x, float y, float out[4])
{
    float weights[4] = { (1 - x) * (1 - y), x * (1 - y), (1 - x) * y, x * y };
    for (int channel = 0; channel < 4; ++channel) {
        out[channel] = 0;
        for (int corner = 0; corner < 4; ++corner)
            out[channel] += colors[corner][channel] * weights[corner];
    }
}

// A map's transform around the texture's center, see the spec's "texture_transform".
void transformUv(float translateU, float translateV, float rot, float scaleU, float scaleV, float& u, float& v)
{
    float radians = rot * kPi / 180;
    float cosine = std::cos(radians);
    float sine = std::sin(radians);
    float du = u - 0.5f;
    float dv = v - 0.5f;
    u = 0.5f + translateU + cosine * scaleU * du - sine * scaleV * dv;
    v = 0.5f + translateV + sine * scaleU * du + cosine * scaleV * dv;
}

float leftOf(const browser_ui::Pane& pane, float width)
{
    return pane.originX == browser_ui::OriginX::Left ? 0 : pane.originX == browser_ui::OriginX::Right ? -width : -width / 2;
}

float topOf(const browser_ui::Pane& pane, float height)
{
    return pane.originY == browser_ui::OriginY::Top ? 0 : pane.originY == browser_ui::OriginY::Bottom ? -height : -height / 2;
}

// A text in the console's font, which fontconfig hands out for sans-serif once the engine has
// started, as straight RGBA: each line from the top color at its top to the bottom color at its
// bottom, lined up the way the pane says. The lines sit from the pane's top, center or bottom, a
// line space apart, and charSpace is added after each glyph. With a bitmap font, whose glyphs
// cover every character in text, the lines are set in it instead, at the line height over its line feed.
std::unique_ptr<Image> drawText(const std::string& text, int width, int height, float size, float lineHeight, float ascent,
    float lineSpace, float charSpace, browser_ui::OriginX align, browser_ui::OriginY origin, const float top[4], const float bottom[4],
    const Bffnt* bitmap = nullptr)
{
    struct BitmapLine {
        std::vector<Bffnt::Glyph> glyphs;
        float x, top;
    };
    std::vector<BitmapLine> bitmapLines;
    auto image = std::make_unique<Image>();
    image->width = width;
    image->height = height;
    image->serial = newImageSerial();
    image->rgba.assign(static_cast<size_t>(width) * height * 4, 0);
    cairo_surface_t* surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    cairo_t* cr = cairo_create(surface);
    cairo_select_font_face(cr, "sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
    cairo_set_font_size(cr, size);
    std::vector<std::string> lines;
    for (size_t at = 0; at <= text.size();) {
        size_t end = text.find('\n', at);
        if (end == std::string::npos)
            end = text.size();
        lines.push_back(text.substr(at, end - at));
        at = end + 1;
    }
    TextBlock block = textBlock(origin, height, static_cast<int>(lines.size()), lineHeight, lineSpace);
    for (size_t index = 0; index < lines.size(); ++index) {
        float lineTop = block.first + index * block.pitch;
        if (bitmap) {
            BitmapLine line;
            if (bitmapGlyphs(*bitmap, lines[index], line.glyphs)) {
                float lineWidth = bitmapLineWidth(line.glyphs, lineHeight / bitmap->lineFeed(), charSpace);
                line.x = align == browser_ui::OriginX::Left ? 0 : align == browser_ui::OriginX::Right ? width - lineWidth : (width - lineWidth) / 2;
                line.top = lineTop;
                bitmapLines.push_back(std::move(line));
                continue;
            }
        }
        cairo_pattern_t* pattern = cairo_pattern_create_linear(0, lineTop, 0, lineTop + lineHeight);
        cairo_pattern_add_color_stop_rgba(pattern, 0, top[0], top[1], top[2], top[3]);
        cairo_pattern_add_color_stop_rgba(pattern, 1, bottom[0], bottom[1], bottom[2], bottom[3]);
        cairo_set_source(cr, pattern);
        cairo_pattern_destroy(pattern);
        cairo_text_extents_t extents;
        cairo_text_extents(cr, lines[index].c_str(), &extents);
        cairo_glyph_t* glyphs = nullptr;
        int glyphCount = 0;
        if (charSpace != 0) {
            cairo_scaled_font_text_to_glyphs(cairo_get_scaled_font(cr), 0, 0, lines[index].c_str(), -1, &glyphs, &glyphCount, nullptr, nullptr, nullptr);
            if (!glyphCount) {
                cairo_glyph_free(glyphs);
                glyphs = nullptr;
            }
        }
        float lineWidth = textLineWidth(extents.x_advance, glyphCount, charSpace);
        float x = align == browser_ui::OriginX::Left ? 0 : align == browser_ui::OriginX::Right ? width - lineWidth : (width - lineWidth) / 2;
        if (glyphs) {
            for (int glyph = 0; glyph < glyphCount; ++glyph) {
                glyphs[glyph].x += x + glyph * charSpace;
                glyphs[glyph].y += lineTop + ascent;
            }
            cairo_show_glyphs(cr, glyphs, glyphCount);
            cairo_glyph_free(glyphs);
        } else {
            cairo_move_to(cr, x, lineTop + ascent);
            cairo_show_text(cr, lines[index].c_str());
        }
    }
    cairo_destroy(cr);
    cairo_surface_flush(surface);
    const auto* pixels = cairo_image_surface_get_data(surface);
    int stride = cairo_image_surface_get_stride(surface);
    for (int y = 0; y < height; ++y) {
        const auto* row = reinterpret_cast<const uint32_t*>(pixels + static_cast<size_t>(y) * stride);
        for (int x = 0; x < width; ++x) {
            uint32_t pixel = row[x];
            uint32_t alpha = pixel >> 24;
            uint8_t* out = &image->rgba[(static_cast<size_t>(y) * width + x) * 4];
            if (!alpha)
                continue;
            out[0] = static_cast<uint8_t>(std::min<uint32_t>(255, ((pixel >> 16) & 0xff) * 255 / alpha));
            out[1] = static_cast<uint8_t>(std::min<uint32_t>(255, ((pixel >> 8) & 0xff) * 255 / alpha));
            out[2] = static_cast<uint8_t>(std::min<uint32_t>(255, (pixel & 0xff) * 255 / alpha));
            out[3] = static_cast<uint8_t>(alpha);
        }
    }
    cairo_surface_destroy(surface);
    for (const BitmapLine& line : bitmapLines)
        drawBitmapLine(*bitmap, line.glyphs, lineHeight / bitmap->lineFeed(), charSpace, line.x, line.top, lineHeight, top, bottom, width, height, image->rgba);
    return image;
}

} // namespace

uint32_t newImageSerial()
{
    static uint32_t last = 0;
    return ++last;
}

const browser_ui::Layout* findLayout(const char* name)
{
    for (auto* layout : kPackagedLayouts) {
        if (!strcmp(layout->name, name))
            return layout;
    }
    return nullptr;
}

Scene::Scene(const browser_ui::Layout& layout)
    : Scene(layout, 0)
{
}

Scene::~Scene() = default;

Scene::Scene(const browser_ui::Layout& layout, int depth)
    : m_layout(layout)
    , m_depth(depth)
    , m_children(layout.paneCount)
    , m_texts(layout.paneCount)
    , m_textSizes(layout.paneCount, 1)
    , m_textImages(layout.paneCount)
    , m_images(layout.paneCount, nullptr)
    , m_attached(layout.paneCount)
    , m_parts(layout.paneCount)
    , m_partsMade(layout.paneCount)
{
    for (int pane = 0; pane < layout.paneCount; ++pane) {
        int parent = layout.panes[pane].parent;
        if (parent < 0)
            m_root = pane;
        else
            m_children[parent].push_back(pane);
    }
    reset();
}

void Scene::reset()
{
    m_panes.resize(m_layout.paneCount);
    for (int index = 0; index < m_layout.paneCount; ++index) {
        const auto& pane = m_layout.panes[index];
        auto& state = m_panes[index];
        state = { pane.x, pane.y, pane.rotX, pane.rotY, pane.rotZ, pane.scaleX, pane.scaleY, pane.width, pane.height, static_cast<float>(pane.alpha), pane.visible, { } };
        bool text = pane.type == browser_ui::PaneType::Text && pane.text >= 0;
        bool window = pane.type == browser_ui::PaneType::Window && pane.window >= 0;
        for (int corner = 0; corner < 4; ++corner) {
            // A text pane's top corners hold its top color and its bottom corners its bottom one.
            // A window's are its content's, which its color animations drive.
            const auto& color = text ? (corner < 2 ? m_layout.texts[pane.text].colorTop : m_layout.texts[pane.text].colorBottom)
                : window             ? m_layout.windows[pane.window].contentVertexColors[corner]
                                     : pane.vertexColors[corner];
            float channels[4] = { static_cast<float>(color.r), static_cast<float>(color.g), static_cast<float>(color.b), static_cast<float>(color.a) };
            std::copy(channels, channels + 4, state.vertexColors[corner]);
        }
    }
    m_materials.resize(m_layout.materialCount);
    for (int index = 0; index < m_layout.materialCount; ++index) {
        const auto& material = m_layout.materials[index];
        auto& state = m_materials[index];
        const browser_ui::Rgba* colors[2] = { &material.black, &material.white };
        float* targets[2] = { state.black, state.white };
        for (int which = 0; which < 2; ++which) {
            targets[which][0] = colors[which]->r / 255.0f;
            targets[which][1] = colors[which]->g / 255.0f;
            targets[which][2] = colors[which]->b / 255.0f;
            targets[which][3] = colors[which]->a / 255.0f;
        }
        for (int map = 0; map < 3; ++map) {
            const auto& ref = material.maps[map];
            state.maps[map] = { ref.texture, ref.u, ref.v, ref.rot, ref.scaleU, ref.scaleV };
        }
    }
    for (auto& part : m_parts) {
        if (part)
            part->reset();
    }
}

void Scene::animate(int animation, float frame, int group)
{
    std::vector<bool> wanted;
    if (group >= 0 && group < m_layout.groupCount) {
        wanted.assign(m_layout.paneCount, false);
        const auto& members = m_layout.groups[group];
        for (int member = 0; member < members.memberCount; ++member)
            wanted[m_layout.groupMembers[members.firstMember + member]] = true;
    }
    animateWhere(animation, frame, wanted);
}

void Scene::animate(int animation, float frame, const std::vector<int>& panes)
{
    std::vector<bool> wanted(m_layout.paneCount, false);
    for (int pane : panes) {
        if (pane >= 0 && pane < m_layout.paneCount)
            wanted[pane] = true;
    }
    animateWhere(animation, frame, wanted);
}

void Scene::animateWhere(int animation, float frame, const std::vector<bool>& wanted)
{
    if (animation < 0 || animation >= m_layout.animationCount)
        return;
    const auto& info = m_layout.animations[animation];
    // An animation stops at its last frame, and keys past it never show.
    if (frame < 0 || frame > info.frames)
        frame = info.frames;
    for (int index = 0; index < info.trackCount; ++index) {
        const auto& track = m_layout.tracks[info.firstTrack + index];
        if (!track.keyCount)
            continue;
        // A track that names a pane or material the layout doesn't have points at nothing.
        int owner = track.pane >= 0 ? track.pane : track.material >= 0 ? m_layout.materials[track.material].owner : -1;
        if (owner < 0 || (!wanted.empty() && !wanted[owner]))
            continue;
        float value = valueAt(m_layout, track, frame);
        auto prop = track.prop;
        if (track.pane >= 0) {
            auto& pane = m_panes[track.pane];
            switch (prop) {
            case Prop::X:
                pane.x = value;
                break;
            case Prop::Y:
                pane.y = value;
                break;
            case Prop::RotX:
                pane.rotX = value;
                break;
            case Prop::RotY:
                pane.rotY = value;
                break;
            case Prop::RotZ:
                pane.rotZ = value;
                break;
            case Prop::ScaleX:
                pane.scaleX = value;
                break;
            case Prop::ScaleY:
                pane.scaleY = value;
                break;
            case Prop::Width:
                pane.width = value;
                break;
            case Prop::Height:
                pane.height = value;
                break;
            case Prop::Alpha:
                pane.alpha = value;
                break;
            case Prop::Visible:
                pane.visible = value >= 0.5f;
                break;
            default:
                if (prop >= Prop::LtR && prop <= Prop::RbA) {
                    int offset = static_cast<int>(prop) - static_cast<int>(Prop::LtR);
                    pane.vertexColors[offset / 4][offset % 4] = value;
                    // A text pane has one top and one bottom color, which either corner sets.
                    if (m_layout.panes[track.pane].type == browser_ui::PaneType::Text)
                        pane.vertexColors[(offset / 4) ^ 1][offset % 4] = value;
                }
                break;
            }
            continue;
        }
        auto& material = m_materials[track.material];
        if (prop >= Prop::BlackR && prop <= Prop::BlackA)
            material.black[static_cast<int>(prop) - static_cast<int>(Prop::BlackR)] = value / 255;
        else if (prop >= Prop::WhiteR && prop <= Prop::WhiteA)
            material.white[static_cast<int>(prop) - static_cast<int>(Prop::WhiteR)] = value / 255;
        else if (track.texMap < m_layout.materials[track.material].mapCount) {
            auto& map = material.maps[track.texMap];
            switch (prop) {
            case Prop::TexPattern: {
                int pattern = roundEven(value);
                if (pattern >= 0 && pattern < info.patternCount)
                    map.texture = m_layout.patterns[info.firstPattern + pattern];
                break;
            }
            case Prop::TexU:
                map.u = value;
                break;
            case Prop::TexV:
                map.v = value;
                break;
            case Prop::TexRot:
                map.rot = value;
                break;
            case Prop::TexScaleU:
                map.scaleU = value;
                break;
            case Prop::TexScaleV:
                map.scaleV = value;
                break;
            default:
                break;
            }
        }
    }
}

void Scene::setText(int pane, std::string text)
{
    if (pane >= 0 && pane < m_layout.paneCount)
        m_texts[pane] = std::move(text);
}

void Scene::setTextSize(int pane, float fraction)
{
    if (pane >= 0 && pane < m_layout.paneCount)
        m_textSizes[pane] = fraction;
}

float Scene::textWidth(int pane, const std::string& text) const
{
    if (pane < 0 || pane >= m_layout.paneCount || m_layout.panes[pane].text < 0)
        return 0;
    const auto& style = m_layout.texts[m_layout.panes[pane].text];
    if (const Bffnt* bitmap = style.bitmapFont ? bitmapFonts().get(style.bitmapFont) : nullptr) {
        std::vector<Bffnt::Glyph> line;
        if (text.find('\n') == std::string::npos && bitmapGlyphs(*bitmap, text, line))
            return bitmapLineWidth(line, style.linePx * m_textSizes[pane] / bitmap->lineFeed(), style.charSpace);
    }
    int glyphs = 0;
    for (unsigned char byte : text)
        glyphs += (byte & 0xc0) != 0x80;
    double advance = TextMeasure::advance("sans-serif", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL, std::max(1, roundEven(style.emPx * m_textSizes[pane])), text);
    return textLineWidth(advance, glyphs, style.bitmapFont ? 0 : style.charSpace);
}

void Scene::setVisible(int pane, bool visible)
{
    if (pane >= 0 && pane < m_layout.paneCount)
        m_panes[pane].visible = visible;
}

float Scene::width(int pane) const
{
    return pane >= 0 && pane < m_layout.paneCount ? m_panes[pane].width : 0;
}

void Scene::setWidth(int pane, float width)
{
    if (pane >= 0 && pane < m_layout.paneCount)
        m_panes[pane].width = width;
}

float Scene::height(int pane) const
{
    return pane >= 0 && pane < m_layout.paneCount ? m_panes[pane].height : 0;
}

void Scene::setHeight(int pane, float height)
{
    if (pane >= 0 && pane < m_layout.paneCount)
        m_panes[pane].height = height;
}

void Scene::setRotation(int pane, float degrees)
{
    if (pane >= 0 && pane < m_layout.paneCount)
        m_panes[pane].rotZ = degrees;
}

float Scene::x(int pane) const
{
    return pane >= 0 && pane < m_layout.paneCount ? m_panes[pane].x : 0;
}

float Scene::alpha(int pane) const
{
    return pane >= 0 && pane < m_layout.paneCount ? m_panes[pane].alpha : 0;
}

float Scene::scaleX(int pane) const
{
    return pane >= 0 && pane < m_layout.paneCount ? m_panes[pane].scaleX : 1;
}

float Scene::rotationX(int pane) const
{
    return pane >= 0 && pane < m_layout.paneCount ? m_panes[pane].rotX : 0;
}

void Scene::setX(int pane, float x)
{
    if (pane >= 0 && pane < m_layout.paneCount)
        m_panes[pane].x = x;
}

float Scene::y(int pane) const
{
    return pane >= 0 && pane < m_layout.paneCount ? m_panes[pane].y : 0;
}

void Scene::setY(int pane, float y)
{
    if (pane >= 0 && pane < m_layout.paneCount)
        m_panes[pane].y = y;
}

void Scene::setScaleX(int pane, float scale)
{
    if (pane >= 0 && pane < m_layout.paneCount)
        m_panes[pane].scaleX = scale;
}

void Scene::setImage(int pane, const Image* image)
{
    if (pane >= 0 && pane < m_layout.paneCount)
        m_images[pane] = image;
}

void Scene::attach(int pane, std::vector<Attached> scenes)
{
    if (pane >= 0 && pane < m_layout.paneCount)
        m_attached[pane] = std::move(scenes);
}

Scene* Scene::part(int pane)
{
    if (pane < 0 || pane >= m_layout.paneCount || m_layout.panes[pane].type != browser_ui::PaneType::Part || m_depth >= kMaxPartDepth)
        return nullptr;
    if (!m_partsMade[pane]) {
        m_partsMade[pane] = true;
        if (auto* layout = findLayout(m_layout.panes[pane].part)) {
            m_parts[pane].reset(new Scene(*layout, m_depth + 1));
            m_parts[pane]->m_magnifyX = m_layout.panes[pane].magnifyX;
            m_parts[pane]->m_magnifyY = m_layout.panes[pane].magnifyY;
        }
    }
    return m_parts[pane].get();
}

float Scene::drawnWidth(int pane) const
{
    return m_panes[pane].width * (m_layout.panes[pane].magnified ? m_magnifyX : 1);
}

float Scene::drawnHeight(int pane) const
{
    return m_panes[pane].height * (m_layout.panes[pane].magnified ? m_magnifyY : 1);
}

Scene::Placement Scene::child(const Placement& parent, int pane) const
{
    const auto& state = m_panes[pane];
    const auto& info = m_layout.panes[pane];
    // A pane a part's magnify resizes counts its position and size times the magnify.
    float x = magnified(state.x, info.magnified, m_magnifyX);
    float y = magnified(state.y, info.magnified, m_magnifyY);
    // A parent origin other than center counts the pane's position from that edge of its parent.
    if (info.parent >= 0) {
        const auto& parentInfo = m_layout.panes[info.parent];
        float parentWidth = drawnWidth(info.parent);
        float parentHeight = drawnHeight(info.parent);
        float parentLeft = leftOf(parentInfo, parentWidth);
        float parentTop = topOf(parentInfo, parentHeight);
        if (info.parentOriginX != browser_ui::OriginX::Center)
            x += info.parentOriginX == browser_ui::OriginX::Left ? parentLeft : parentLeft + parentWidth;
        if (info.parentOriginY != browser_ui::OriginY::Center)
            y += info.parentOriginY == browser_ui::OriginY::Top ? parentTop : parentTop + parentHeight;
    }
    Placement placement;
    static_cast<Basis&>(placement) = composeBasis(parent, x, y, state.rotX, state.rotY, state.rotZ, state.scaleX, state.scaleY);
    placement.visible = parent.visible && state.visible;
    // A pane with influenced alpha hands its children the alpha it draws at, and one without hands
    // on what it was handed.
    placement.alpha = info.influencedAlpha ? state.alpha / 255 * parent.alpha : parent.alpha;
    return placement;
}

Scene::Placement Scene::placeOf(int pane, float originX, float originY, float scaleX, float scaleY) const
{
    // Down from the root, each pane placed from its parent's origin point.
    std::vector<int> chain;
    for (int at = pane; at >= 0; at = m_layout.panes[at].parent)
        chain.push_back(at);
    Placement placement;
    placement.a = scaleX;
    placement.d = scaleY;
    placement.tx = originX;
    placement.ty = originY;
    placement.alpha = 1;
    placement.visible = true;
    for (auto at = chain.rbegin(); at != chain.rend(); ++at)
        placement = child(placement, *at);
    return placement;
}

PaneRect Scene::rectOf(int pane, const Placement& placement) const
{
    const auto& info = m_layout.panes[pane];
    int width = roundEven(drawnWidth(pane) * std::hypot(placement.a, placement.b));
    int height = roundEven(drawnHeight(pane) * std::hypot(placement.c, placement.d));
    float left = info.originX == browser_ui::OriginX::Left ? placement.tx
        : info.originX == browser_ui::OriginX::Right  ? placement.tx - width
                                                      : placement.tx - width / 2.0f;
    float top = info.originY == browser_ui::OriginY::Top ? placement.ty
        : info.originY == browser_ui::OriginY::Bottom ? placement.ty - height
                                                      : placement.ty - height / 2.0f;
    return { roundEven(left), roundEven(top), width, height };
}

PanePoint Scene::origin(int pane, float originX, float originY) const
{
    if (pane < 0 || pane >= m_layout.paneCount)
        return { originX, originY, 1, 1 };
    Placement placement = placeOf(pane, originX, originY);
    return { placement.tx, placement.ty, std::hypot(placement.a, placement.b), std::hypot(placement.c, placement.d) };
}

PaneRect Scene::paneRect(int pane, float originX, float originY) const
{
    if (pane < 0 || pane >= m_layout.paneCount)
        return { };
    return rectOf(pane, placeOf(pane, originX, originY));
}

PaneRect Scene::paneRect(int pane, const PanePoint& at) const
{
    if (pane < 0 || pane >= m_layout.paneCount)
        return { };
    return rectOf(pane, placeOf(pane, at.x, at.y, at.scaleX, at.scaleY));
}

void Scene::corners(const Placement& placement, float left, float top, float width, float height, Quad& quad) const
{
    for (int corner = 0; corner < 4; ++corner) {
        float x = left + kCornerX[corner] * width;
        float y = top + kCornerY[corner] * height;
        quad.x[corner] = placement.a * x + placement.c * y + placement.tx;
        quad.y[corner] = placement.b * x + placement.d * y + placement.ty;
    }
}

void Scene::projectMaps(int materialIndex, Quad& quad) const
{
    const auto& material = m_layout.materials[materialIndex];
    const auto& state = m_materials[materialIndex];
    ProjectedMaps maps;
    if (!(m_patternMaps && patternMaps(material, maps)) && !projectedMaps(material, maps)) {
        if (secondMap(material, quad.second)) {
            quad.secondCoords = true;
            quad.projected = state.maps[1].texture;
            quad.projectedWrapU = material.maps[1].wrapU;
            quad.projectedWrapV = material.maps[1].wrapV;
        }
        return;
    }
    quad.projected = state.maps[maps.projected].texture;
    quad.projectedWrapU = material.maps[maps.projected].wrapU;
    quad.projectedWrapV = material.maps[maps.projected].wrapV;
    quad.projectedStages = maps.stages;
    quad.projectedAdd = maps.add;
    if (maps.pattern) {
        quad.projectedPattern = true;
        quad.projectedTile = quad.projected >= 0 ? browser_ui::kTextures[quad.projected].width : 0;
        // The map's turn and move, which the select frame's shimmer animates. Its scale stays out:
        // the spinner's tail, at 1.5, matches the stock capture at one texel to the pixel.
        const auto& map = state.maps[maps.projected];
        float radians = map.rot * kPi / 180;
        float cosine = std::cos(radians);
        float sine = std::sin(radians);
        const float matrix[6] = { cosine, -sine, map.u, sine, cosine, map.v };
        std::copy(matrix, matrix + 6, quad.projectedMatrix);
    }
    if (maps.warp >= 0) {
        quad.warp = state.maps[maps.warp].texture;
        quad.warpScaleU = material.indirectScaleU;
        quad.warpScaleV = material.indirectScaleV;
    }
}

void Scene::secondCoords(int materialIndex, const float us[4], const float vs[4], Quad& quad) const
{
    if (!quad.secondCoords)
        return;
    const auto& map = m_materials[materialIndex].maps[1];
    for (int corner = 0; corner < 4; ++corner) {
        float u = us[corner];
        float v = vs[corner];
        transformUv(map.u, map.v, map.rot, map.scaleU, map.scaleV, u, v);
        quad.u2[corner] = u;
        quad.v2[corner] = v;
    }
}

void Scene::emit(std::vector<Quad>& quads, float originX, float originY)
{
    Placement root;
    root.tx = originX;
    root.ty = originY;
    root.alpha = 1;
    root.visible = true;
    emitPane(quads, m_root, root);
}

void Scene::emitPane(std::vector<Quad>& quads, int pane, const Placement& parent)
{
    const auto& info = m_layout.panes[pane];
    // A pane with influenced alpha at 0 takes everything under it out along with it.
    if (info.influencedAlpha && m_panes[pane].alpha <= 0)
        return;
    Placement placement = child(parent, pane);
    // What it draws at goes in whole steps, the console's global alpha being a byte.
    float alpha = std::floor(m_panes[pane].alpha * parent.alpha) / 255;
    if (placement.visible && alpha > 0) {
        switch (info.type) {
        case browser_ui::PaneType::Picture:
            emitPicture(quads, pane, placement, alpha);
            break;
        case browser_ui::PaneType::Window:
            emitWindow(quads, pane, placement, alpha);
            break;
        case browser_ui::PaneType::Text:
            emitText(quads, pane, placement, alpha);
            break;
        default:
            break;
        }
    }
    if (info.type == browser_ui::PaneType::Part && placement.visible) {
        if (Scene* sub = part(pane)) {
            sub->emitPane(quads, sub->m_root, placement);
        }
    }
    if (placement.visible) {
        for (const auto& attached : m_attached[pane]) {
            Placement inner = placement;
            inner.tx += placement.a * attached.offsetX;
            inner.ty += placement.b * attached.offsetX;
            attached.scene->emitPane(quads, attached.scene->m_root, inner);
        }
    }
    for (int child : m_children[pane])
        emitPane(quads, child, placement);
}

void Scene::emitPicture(std::vector<Quad>& quads, int pane, const Placement& placement, float alpha)
{
    const auto& info = m_layout.panes[pane];
    if (info.material < 0)
        return;
    const auto& material = m_layout.materials[info.material];
    const auto& state = m_materials[info.material];
    const auto& paneState = m_panes[pane];
    Quad quad;
    quad.material = &material;
    // An image the app gave the pane goes where its first texture would.
    if (m_images[pane]) {
        quad.image = m_images[pane];
        const auto& blend = material.blend;
        if (quad.image->premultiplied && blendKind(blend.used, blend.op == browser_ui::BlendOp::Add, blend.source, blend.destination) == BlendKind::Over) {
            if (auto spare = spareMaterial(SparePane::PremultipliedAlpha))
                quad.material = spare;
        }
    } else if (material.mapCount) {
        quad.texture = state.maps[0].texture;
        projectMaps(info.material, quad);
    }
    if (material.mapCount) {
        quad.wrapU = material.maps[0].wrapU;
        quad.wrapV = material.maps[0].wrapV;
        quad.linear = material.maps[0].linear;
    }
    corners(placement, leftOf(info, drawnWidth(pane)), topOf(info, drawnHeight(pane)), drawnWidth(pane), drawnHeight(pane), quad);
    const auto& map = state.maps[0];
    if (!quad.image) {
        const float us[4] = { info.uv[0][0], info.uv[1][0], info.uv[2][0], info.uv[3][0] };
        const float vs[4] = { info.uv[0][1], info.uv[1][1], info.uv[2][1], info.uv[3][1] };
        secondCoords(info.material, us, vs, quad);
    }
    for (int corner = 0; corner < 4; ++corner) {
        float u = info.uv[corner][0];
        float v = info.uv[corner][1];
        if (material.mapCount)
            transformUv(map.u, map.v, map.rot, map.scaleU, map.scaleV, u, v);
        quad.u[corner] = u;
        quad.v[corner] = v;
        for (int channel = 0; channel < 4; ++channel)
            quad.color[corner][channel] = paneState.vertexColors[corner][channel] / 255;
        quad.color[corner][3] *= alpha;
    }
    std::copy(state.black, state.black + 4, quad.black);
    std::copy(state.white, state.white + 4, quad.white);
    foldInvalidGrad(material, quad.white);
    quads.push_back(quad);
}

void Scene::emitWindow(std::vector<Quad>& quads, int pane, const Placement& placement, float alpha)
{
    const auto& info = m_layout.panes[pane];
    if (info.window < 0)
        return;
    const auto& window = m_layout.windows[info.window];
    const auto& paneState = m_panes[pane];
    float w = drawnWidth(pane);
    float h = drawnHeight(pane);
    float left = leftOf(info, w);
    float top = topOf(info, h);
    bool around = window.kind == browser_ui::WindowKind::Around;
    // A horizontal window's frames run its full height.
    float l = window.frameSize[0];
    float r = window.frameSize[1];
    float t = around ? window.frameSize[2] : 0;
    float b = around ? window.frameSize[3] : 0;

    // The content's vertex colors, which color the whole window when it says so, frames and
    // content in one blend, and only the content when it doesn't.
    float colors[4][4];
    for (int corner = 0; corner < 4; ++corner) {
        for (int channel = 0; channel < 4; ++channel)
            colors[corner][channel] = paneState.vertexColors[corner][channel] / 255.0f;
    }
    auto textureSize = [&](int materialIndex, float& width, float& height) {
        width = height = 1;
        if (materialIndex < 0 || !m_layout.materials[materialIndex].mapCount)
            return;
        int texture = m_materials[materialIndex].maps[0].texture;
        if (texture >= 0 && texture < browser_ui::TextureCount) {
            width = std::max<float>(1, browser_ui::kTextures[texture].width);
            height = std::max<float>(1, browser_ui::kTextures[texture].height);
        }
    };
    // A quad at x0, y0 of the window with the texture coordinates at its edges given before the
    // map's transform. The textures come from one material, and the tint, blend and alpha test
    // from another, which is the same one except for a horizontal window's content.
    auto piece = [&](int textureMaterial, int lookMaterial, float x0, float y0, float width, float height, const float us[4], const float vs[4],
                     const float (*corners)[4]) {
        if (width <= 0 || height <= 0 || textureMaterial < 0 || lookMaterial < 0)
            return;
        const auto& material = m_layout.materials[textureMaterial];
        const auto& state = m_materials[textureMaterial];
        const auto& look = m_materials[lookMaterial];
        Quad quad;
        quad.material = &m_layout.materials[lookMaterial];
        if (material.mapCount) {
            quad.texture = state.maps[0].texture;
            quad.wrapU = material.maps[0].wrapU;
            quad.wrapV = material.maps[0].wrapV;
            quad.linear = material.maps[0].linear;
            projectMaps(textureMaterial, quad);
        }
        this->corners(placement, left + x0, top + y0, width, height, quad);
        secondCoords(textureMaterial, us, vs, quad);
        const auto& map = state.maps[0];
        for (int corner = 0; corner < 4; ++corner) {
            float u = us[corner];
            float v = vs[corner];
            if (material.mapCount)
                transformUv(map.u, map.v, map.rot, map.scaleU, map.scaleV, u, v);
            quad.u[corner] = u;
            quad.v[corner] = v;
            std::copy(corners[corner], corners[corner] + 4, quad.color[corner]);
            quad.color[corner][3] *= alpha;
        }
        std::copy(look.black, look.black + 4, quad.black);
        std::copy(look.white, look.white + 4, quad.white);
        foldInvalidGrad(*quad.material, quad.white);
        quads.push_back(quad);
    };
    // A frame quad's corner colors: the window-wide blend where the colors go on everything, and
    // white where they don't.
    auto frameColors = [&](float x0, float y0, float width, float height, float out[4][4]) {
        for (int corner = 0; corner < 4; ++corner) {
            if (window.vertexColorForAll)
                cornerBlend(colors, w > 0 ? (x0 + kCornerX[corner] * width) / w : 0, h > 0 ? (y0 + kCornerY[corner] * height) / h : 0, out[corner]);
            else
                std::fill(out[corner], out[corner] + 4, 1.0f);
        }
    };
    // A frame quad over x0, y0, width, height, its texture coordinates at left, right, top and
    // bottom, flipped left to right with mirrored.
    auto frame = [&](int textureMaterial, int lookMaterial, float x0, float y0, float width, float height, float uLeft, float uRight, float vTop,
                     float vBottom) {
        float us[4] = { uLeft, uRight, uLeft, uRight };
        float vs[4] = { vTop, vTop, vBottom, vBottom };
        float corners[4][4];
        frameColors(x0, y0, width, height, corners);
        piece(textureMaterial, lookMaterial, x0, y0, width, height, us, vs, corners);
    };

    int first = window.frameMaterial[0];
    if (!around) {
        // A horizontal window: a cap at each end and the content between, or, without content, a
        // left piece to the right cap. The left piece runs one texel a pixel from its left edge
        // and the caps stretch their texture over themselves; with one frame the right one is
        // mirrored left to right. A second frame only lends the right cap its textures.
        bool withContent = window.kind == browser_ui::WindowKind::Horizontal;
        int second = window.frameCount >= 2 && !window.oneFrame ? window.frameMaterial[1] : first;
        float textureWidth;
        float textureHeight;
        textureSize(first, textureWidth, textureHeight);
        float leftWidth = withContent ? l : w - r;
        frame(first, first, 0, 0, leftWidth, h, 0, withContent ? 1 : leftWidth / textureWidth, 0, 1);
        bool mirrored = window.oneFrame || window.frameCount < 2;
        frame(second, first, w - r, 0, r, h, mirrored ? 1 : 0, mirrored ? 0 : 1, 0, 1);
        // The content goes last, with its own textures and texture coordinates and the frame's
        // look, where there is some.
        if (withContent && window.drawContent) {
            float x0 = l - window.inflation[0] / 16.0f;
            float width = w - l - r + (window.inflation[0] + window.inflation[1]) / 16.0f;
            float us[4];
            float vs[4];
            float corners[4][4];
            for (int corner = 0; corner < 4; ++corner) {
                us[corner] = window.contentUv[corner][0];
                vs[corner] = window.contentUv[corner][1];
                if (window.vertexColorForAll)
                    cornerBlend(colors, w > 0 ? (l + kCornerX[corner] * (w - l - r)) / w : 0, kCornerY[corner], corners[corner]);
                else
                    std::copy(colors[corner], colors[corner] + 4, corners[corner]);
            }
            piece(window.contentMaterial, first, x0, 0, width, h, us, vs, corners);
        }
        return;
    }

    // Eight frames: the corners at their own size, then the left, right, top and bottom edges
    // between them. Four or one: each corner's piece reaching along one side. Each piece runs one
    // texel a pixel from its own corner, and an edge stretches along its length. The frames go
    // first and the content over them.
    enum Piece { LeftTop, RightTop, LeftBottom, RightBottom, Left, Right, Top, Bottom };
    struct Rect {
        float x, y, width, height;
    };
    bool eight = window.frameCount == 8;
    const Piece order[8] = { LeftTop, RightTop, LeftBottom, RightBottom, Left, Right, Top, Bottom };
    Rect rects[8];
    if (eight) {
        rects[LeftTop] = { 0, 0, l, t };
        rects[RightTop] = { w - r, 0, r, t };
        rects[LeftBottom] = { 0, h - b, l, b };
        rects[RightBottom] = { w - r, h - b, r, b };
        rects[Left] = { 0, t, l, h - t - b };
        rects[Right] = { w - r, t, r, h - t - b };
        rects[Top] = { l, 0, w - l - r, t };
        rects[Bottom] = { l, h - b, w - l - r, b };
    } else {
        rects[LeftTop] = { 0, 0, w - r, t };
        rects[RightTop] = { w - r, 0, r, h - b };
        rects[LeftBottom] = { 0, t, l, h - t };
        rects[RightBottom] = { l, h - b, w - l, b };
    }
    int pieces = eight ? 8 : 4;
    for (int index = 0; index < pieces && (window.oneFrame || index < window.frameCount); ++index) {
        Piece at = order[index];
        const Rect& rect = rects[at];
        int materialIndex = window.frameMaterial[window.oneFrame ? 0 : index];
        if (materialIndex < 0)
            continue;
        float textureWidth;
        float textureHeight;
        textureSize(materialIndex, textureWidth, textureHeight);
        bool right = at == RightTop || at == RightBottom || at == Right;
        bool bottom = at == LeftBottom || at == RightBottom || at == Bottom;
        float uLeft = right ? 1 - rect.width / textureWidth : 0;
        float uRight = right ? 1 : rect.width / textureWidth;
        float vTop = bottom ? 1 - rect.height / textureHeight : 0;
        float vBottom = bottom ? 1 : rect.height / textureHeight;
        if (at == Top || at == Bottom) {
            uLeft = 0;
            uRight = 1;
        }
        if (at == Left || at == Right) {
            vTop = 0;
            vBottom = 1;
        }
        if (window.oneFrame) {
            if (at == RightTop || at == RightBottom) {
                uLeft = 1 - uLeft;
                uRight = 1 - uRight;
            }
            if (at == LeftBottom || at == RightBottom) {
                vTop = 1 - vTop;
                vBottom = 1 - vBottom;
            }
        }
        frame(materialIndex, materialIndex, rect.x, rect.y, rect.width, rect.height, uLeft, uRight, vTop, vBottom);
    }
    // The content, where there is some. With the colors on the whole window its corners take the
    // blend at the frame's inner edges, which an inflated content doesn't move.
    float cx = l - window.inflation[0] / 16.0f;
    float cy = t - window.inflation[2] / 16.0f;
    float cw = w - l - r + (window.inflation[0] + window.inflation[1]) / 16.0f;
    float ch = h - t - b + (window.inflation[2] + window.inflation[3]) / 16.0f;
    if (window.drawContent && cx >= 0 && cy >= 0) {
        float us[4];
        float vs[4];
        float corners[4][4];
        for (int corner = 0; corner < 4; ++corner) {
            us[corner] = window.contentUv[corner][0];
            vs[corner] = window.contentUv[corner][1];
            if (window.vertexColorForAll)
                cornerBlend(colors, w > 0 ? (l + kCornerX[corner] * (w - l - r)) / w : 0, h > 0 ? (t + kCornerY[corner] * (h - t - b)) / h : 0,
                    corners[corner]);
            else
                std::copy(colors[corner], colors[corner] + 4, corners[corner]);
        }
        piece(window.contentMaterial, window.contentMaterial, cx, cy, cw, ch, us, vs, corners);
    }
}

Scene::TextHold::TextHold(bool on)
    : m_on(on && g_textHoldEnabled)
{
    if (m_on)
        ++g_textHolds;
}

Scene::TextHold::~TextHold()
{
    if (m_on)
        --g_textHolds;
}

void Scene::setTextHoldEnabled(bool on)
{
    g_textHoldEnabled = on;
}

unsigned long Scene::textRasters()
{
    return g_textRasters;
}

void Scene::emitText(std::vector<Quad>& quads, int pane, const Placement& placement, float alpha)
{
    const auto& info = m_layout.panes[pane];
    const std::string& text = m_texts[pane];
    if (text.empty() || info.text < 0)
        return;
    const auto& style = m_layout.texts[info.text];
    const auto& paneState = m_panes[pane];
    float scaleX = std::hypot(placement.a, placement.b);
    float scaleY = std::hypot(placement.c, placement.d);
    bool hold = g_textHolds > 0;
    if (hold) {
        scaleX = std::max(scaleX, 1.0f);
        scaleY = std::max(scaleY, 1.0f);
    }
    int width = std::max(1, roundEven(drawnWidth(pane) * scaleX));
    int height = std::max(1, roundEven(drawnHeight(pane) * scaleY));
    float size = std::max(1, roundEven(style.emPx * m_textSizes[pane] * scaleY));
    // The text's colors times its material's white, top and bottom.
    float colors[3][4] { };
    const float* white = info.material >= 0 ? m_materials[info.material].white : nullptr;
    for (int channel = 0; channel < 4; ++channel) {
        float tint = white ? white[channel] : 1;
        colors[0][channel] = tint * paneState.vertexColors[0][channel] / 255;
        colors[1][channel] = tint * paneState.vertexColors[2][channel] / 255;
    }
    auto& cached = m_textImages[pane];
    // A held image stands in only when it's the same shape, so a pane that's changing width draws again.
    bool stands = hold && cached.image && cached.width >= width && cached.height >= height && cached.size >= size
        && std::abs(static_cast<float>(cached.width) / width - static_cast<float>(cached.height) / height) <= 0.03f + 2.0f / std::min(width, height);
    bool sameText = cached.image && cached.text == text
        && (stands || (cached.width == width && cached.height == height && cached.size == size));
    bool same = sameText && !memcmp(cached.colors, colors, sizeof colors);
    float lineScale = m_textSizes[pane] * scaleY;
    // A bitmap font's spacing is for its own glyphs, not the console font standing in for it.
    const Bffnt* bitmap = style.bitmapFont ? bitmapFonts().get(style.bitmapFont) : nullptr;
    if (bitmap && !bitmapCovers(*bitmap, text))
        bitmap = nullptr;
    float spacing = style.bitmapFont && !bitmap ? 0 : style.charSpace * scaleX;
    auto draw = [&](const float top[4], const float bottom[4]) {
        ++g_textRasters;
        return drawText(text, width, height, size, style.linePx * lineScale, style.ascentPx * lineScale, style.lineSpace * scaleY,
            spacing, style.alignX, style.alignY, top, bottom, bitmap);
    };
    TextShadow shadow;
    bool shadowed = textShadow(style, shadow);
    if (shadowed && !(sameText && cached.shadow && !memcmp(cached.shadowColors, shadow.colors, sizeof shadow.colors))) {
        memcpy(cached.shadowColors, shadow.colors, sizeof shadow.colors);
        cached.shadow = draw(shadow.colors[0], shadow.colors[1]);
    }
    if (!same) {
        cached.text = text;
        cached.width = width;
        cached.height = height;
        cached.size = size;
        memcpy(cached.colors, colors, sizeof colors);
        cached.image = draw(colors[0], colors[1]);
    }
    // The shadow goes first, moved in the pane's own pixels, then the text over it.
    auto add = [&](const Image* image, float dx, float dy) {
        Quad quad;
        quad.image = image;
        quad.material = info.material >= 0 ? &m_layout.materials[info.material] : nullptr;
        corners(placement, leftOf(info, drawnWidth(pane)) + dx, topOf(info, drawnHeight(pane)) + dy, drawnWidth(pane), drawnHeight(pane), quad);
        for (int corner = 0; corner < 4; ++corner) {
            quad.u[corner] = kCornerX[corner];
            quad.v[corner] = kCornerY[corner];
            std::fill(quad.color[corner], quad.color[corner] + 3, 1.0f);
            quad.color[corner][3] = alpha;
        }
        std::fill(quad.white, quad.white + 4, 1.0f);
        quads.push_back(quad);
    };
    if (shadowed)
        add(cached.shadow.get(), shadow.x, shadow.y);
    add(cached.image.get(), 0, 0);
}

} // namespace BiscottiWeb
