// Layer.h's handing over: each quad into the screen's form, and its texture found or made.

#include "Layer.h"

#include "PaneBlend.h"

#include <algorithm>
#include <vector>

static_assert(static_cast<int>(Present::LayerCombine::Keep) == static_cast<int>(BiscottiWeb::SecondCombine::Keep), "one order for both");

namespace BiscottiWeb {

namespace {

// A missing texture's quads, RGBA.
constexpr uint32_t kFlat = 0x505050ff;

uint32_t packed(const float color[4])
{
    auto byte = [](float value) { return static_cast<uint32_t>(std::clamp(value, 0.0f, 1.0f) * 255 + 0.5f); };
    return byte(color[0]) << 24 | byte(color[1]) << 16 | byte(color[2]) << 8 | byte(color[3]);
}

Present::LayerWrap wrapOf(browser_ui::Wrap wrap)
{
    switch (wrap) {
    case browser_ui::Wrap::Repeat:
        return Present::LayerWrap::Repeat;
    case browser_ui::Wrap::Mirror:
        return Present::LayerWrap::Mirror;
    case browser_ui::Wrap::Clamp:
        break;
    }
    return Present::LayerWrap::Clamp;
}

// A material's blend as the layer has it, false for one that only writes alpha, for masking later
// panes, which isn't drawn.
bool blendOf(const browser_ui::Material* material, Present::LayerBlend& blend, BlendKind& kind)
{
    kind = material ? blendKind(material->blend.used, material->blend.op == browser_ui::BlendOp::Add, material->blend.source,
                          material->blend.destination)
                    : BlendKind::Over;
    switch (kind) {
    case BlendKind::Add:
        blend = Present::LayerBlend::Add;
        return true;
    case BlendKind::Multiply:
        blend = Present::LayerBlend::Multiply;
        return true;
    case BlendKind::Premultiplied:
        blend = Present::LayerBlend::Premultiplied;
        return true;
    case BlendKind::Replace:
        blend = Present::LayerBlend::Replace;
        return true;
    case BlendKind::MaskOnly:
        return false;
    case BlendKind::Over:
        break;
    }
    blend = Present::LayerBlend::Over;
    return true;
}

Present::LayerAlphaTest alphaTestOf(const browser_ui::Material* material)
{
    if (!material)
        return Present::LayerAlphaTest::Always;
    switch (material->alphaCompare) {
    case browser_ui::Compare::Never:
        return Present::LayerAlphaTest::Never;
    case browser_ui::Compare::Less:
        return Present::LayerAlphaTest::Less;
    case browser_ui::Compare::Lequal:
        return Present::LayerAlphaTest::LessOrEqual;
    case browser_ui::Compare::Equal:
        return Present::LayerAlphaTest::Equal;
    case browser_ui::Compare::Nequal:
        return Present::LayerAlphaTest::NotEqual;
    case browser_ui::Compare::Gequal:
        return Present::LayerAlphaTest::GreaterOrEqual;
    case browser_ui::Compare::Greater:
        return Present::LayerAlphaTest::Greater;
    case browser_ui::Compare::Always:
        break;
    }
    return Present::LayerAlphaTest::Always;
}

} // namespace

ScreenLayer::ScreenLayer(Present::Screen& screen)
    : m_screen(screen)
{
}

ScreenLayer::~ScreenLayer()
{
    m_screen.setLayer(true, { });
    m_screen.setLayer(false, { });
    for (auto& [id, texture] : m_textures) {
        if (texture)
            m_screen.removeTexture(texture);
    }
    for (auto& [serial, uploaded] : m_images)
        m_screen.removeTexture(uploaded.texture);
}

size_t ScreenLayer::load(const std::vector<int>& ids, const Look& look, int& files)
{
    size_t total = 0;
    files = 0;
    for (int id : ids) {
        if (id < 0 || id >= browser_ui::TextureCount || m_textures.count(id))
            continue;
        const auto& info = browser_ui::kTextures[id];
        Present::TextureId texture = 0;
        const Present::Asset* asset = look.texture(info.file);
        if (asset && asset->bytes.size() >= static_cast<size_t>(info.imageOffset) + info.imageSize) {
            Present::LayerSurface surface;
            surface.format = static_cast<GX2SurfaceFormat>(info.surfaceFormat);
            surface.tileMode = static_cast<GX2TileMode>(info.tileMode);
            surface.swizzle = info.swizzle;
            surface.width = info.width;
            surface.height = info.height;
            surface.compMap = info.compMap;
            surface.image = asset->bytes.data() + info.imageOffset;
            surface.imageSize = info.imageSize;
            texture = m_screen.addTexture(surface);
            total += asset->bytes.size();
            ++files;
        }
        m_textures[id] = texture;
    }
    return total;
}

int ScreenLayer::addSurface(const Present::LayerSurface& surface)
{
    Present::TextureId texture = m_screen.addTexture(surface);
    if (!texture)
        return -1;
    int id = m_nextSurface++;
    m_textures[id] = texture;
    return id;
}

int ScreenLayer::addScreenTexture(Present::TextureId texture)
{
    if (!texture)
        return -1;
    int id = m_nextSurface++;
    m_textures[id] = texture;
    return id;
}

Present::TextureId ScreenLayer::texture(int id) const
{
    auto found = m_textures.find(id);
    return found != m_textures.end() ? found->second : 0;
}

Present::TextureId ScreenLayer::upload(const Image& image)
{
    auto found = m_images.find(image.serial);
    if (found != m_images.end())
        return found->second.texture;
    if (image.width <= 0 || image.height <= 0 || image.rgba.size() < static_cast<size_t>(image.width) * image.height * 4)
        return 0;
    Present::TextureId texture = m_screen.addTexture(image.width, image.height, image.rgba.data(), image.width * 4);
    if (texture)
        m_images[image.serial] = { texture, { } };
    return texture;
}

void ScreenLayer::show(bool tv, const std::vector<Quad>& quads)
{
    m_screen.setLayer(tv, layerQuads(quads, tv));
    dropUnused();
}

std::vector<Present::LayerQuad> ScreenLayer::pageQuads(const std::vector<Quad>& quads)
{
    m_pageUse = m_pageUse % kPageUses + 1;
    auto layer = layerQuads(quads, 1 + m_pageUse);
    dropUnused();
    return layer;
}

std::vector<Present::LayerQuad> ScreenLayer::layerQuads(const std::vector<Quad>& quads, int use)
{
    for (auto& [serial, uploaded] : m_images)
        uploaded.used[use] = false;
    std::vector<Present::LayerQuad> layer;
    layer.reserve(quads.size());
    // The screen's corners go around: top left, top right, bottom right, bottom left.
    static const int kOrder[4] = { 0, 1, 3, 2 };
    for (const auto& quad : quads) {
        Present::LayerQuad out;
        BlendKind kind;
        if (!blendOf(quad.material, out.blend, kind))
            continue;
        bool flat = false;
        if (quad.texture >= 0) {
            // No texture reads as a white texel, so the quad takes the flat color at its own alpha.
            out.texture = texture(quad.texture);
            if (!out.texture)
                flat = true;
        } else if (quad.image) {
            out.texture = upload(*quad.image);
            if (!out.texture)
                continue;
            m_images[quad.image->serial].used[use] = true;
        }
        for (int corner = 0; corner < 4; ++corner) {
            int from = kOrder[corner];
            float color[4] = { quad.color[from][0], quad.color[from][1], quad.color[from][2], quad.color[from][3] };
            if (kind == BlendKind::Premultiplied)
                premultiplyCorner(color);
            out.corners[corner] = { quad.x[from], quad.y[from], quad.u[from], quad.v[from], packed(color), quad.u2[from], quad.v2[from] };
        }
        out.black = packed(quad.black);
        out.white = flat ? (kFlat & 0xffffff00) | (packed(quad.white) & 0xff) : packed(quad.white);
        out.wrapU = wrapOf(quad.wrapU);
        out.wrapV = wrapOf(quad.wrapV);
        out.alphaTest = alphaTestOf(quad.material);
        out.alphaRef = quad.material ? quad.material->alphaRef : 0;
        bool projected = m_projectedMaps == Projected::All || (m_projectedMaps == Projected::Faces && quad.projectedStages == 2);
        projected = projected && (!quad.projectedAdd || m_barFaces);
        // A pattern is the scene's to ask for, so it draws whatever the faces' setting is.
        if (quad.projectedPattern)
            projected = quad.projectedTile > 0;
        if (quad.secondCoords)
            projected = m_secondMaps;
        if (projected && !flat && quad.projected >= 0) {
            out.projectedAdd = quad.projectedAdd;
            out.projectedTile = quad.projectedPattern ? quad.projectedTile : 0;
            std::copy(quad.projectedMatrix, quad.projectedMatrix + 6, out.projectedMatrix);
            out.secondCoords = quad.secondCoords;
            out.secondColor = static_cast<Present::LayerCombine>(quad.second.color);
            out.secondAlpha = static_cast<Present::LayerCombine>(quad.second.alpha);
            out.projected = texture(quad.projected);
            out.projectedWrapU = wrapOf(quad.projectedWrapU);
            out.projectedWrapV = wrapOf(quad.projectedWrapV);
            if (out.projected && quad.warp >= 0) {
                out.warp = texture(quad.warp);
                out.warpScaleU = quad.warpScaleU;
                out.warpScaleV = quad.warpScaleV;
            }
        }
        layer.push_back(out);
    }
    return layer;
}

void ScreenLayer::dropUnused()
{
    for (auto at = m_images.begin(); at != m_images.end();) {
        if (std::none_of(std::begin(at->second.used), std::end(at->second.used), [](bool used) { return used; })) {
            m_screen.removeTexture(at->second.texture);
            at = m_images.erase(at);
        } else
            ++at;
    }
}

} // namespace BiscottiWeb
