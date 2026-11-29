// The shell's quads on the screen's layer over the page. The browser's textures come from their
// BFLIM files, GX2 surfaces as they are, all put up at startup from what Look read. A quad whose
// texture neither source had draws flat in gray. The app's images, texts and page icons go up
// as textures of their own while quads draw with them, and come down once neither screen does and
// no list of page quads that can still be on the screen does. Everything here runs on the thread
// that drives the page.

#pragma once

#include "Look.h"
#include "Screen.h"
#include "Shell.h"

#include <string>
#include <unordered_map>

namespace BiscottiWeb {

class ScreenLayer : public ChromeLayer {
public:
    explicit ScreenLayer(Present::Screen&);
    ~ScreenLayer() override;

    ScreenLayer(const ScreenLayer&) = delete;
    ScreenLayer& operator=(const ScreenLayer&) = delete;

    // Puts each texture of ids that look has on the screen. Once, before the first show(). Returns
    // how many bytes it put up, and counts the textures in files.
    size_t load(const std::vector<int>& ids, const Look&, int& files);

    // A texture of the app's own for quads to draw with, under an id past the browser_ui ones, -1
    // when the screen didn't take it. The bytes are copied before this returns.
    int addSurface(const Present::LayerSurface&);
    // The same for a texture already on the screen, like the 3D Mii's picture, which stays its
    // owner's.
    int addScreenTexture(Present::TextureId);

    // Which quads read their projected and warp maps (Quad::projected): none, the faces whose
    // combine has a warp stage, the default, or those and the one-stage ones too.
    enum class Projected { None, Faces, All };
    void setProjectedMaps(Projected which) { m_projectedMaps = which; }
    // Whether the faces of the video player's and Image Preview's bars add their projected map to the
    // face art (Quad::projectedAdd), as the console's combine does, or draw the face art alone.
    void setBarFaces(bool on) { m_barFaces = on; }
    // Whether quads with a plain second map (Quad::secondCoords) read it, or draw map 0 alone.
    void setSecondMaps(bool on) { m_secondMaps = on; }
    bool secondMaps() const { return m_secondMaps; }

    void show(bool tv, const std::vector<Quad>&) override;
    // Quads in the page's pixels as the screen's page quads, for Present::Screen::setPageQuads().
    std::vector<Present::LayerQuad> pageQuads(const std::vector<Quad>&);

private:
    // What draws with an image: the GamePad's layer, the TV's, and the last three lists of page
    // quads, since a frame takes a list with the page that came with it, a list or two late when
    // the frames fall behind.
    static constexpr int kPageUses = 3;
    static constexpr int kUses = 2 + kPageUses;

    std::vector<Present::LayerQuad> layerQuads(const std::vector<Quad>&, int use);
    // Takes down the images nothing draws with any more.
    void dropUnused();
    // The texture for a browser_ui texture, 0 for one load() didn't put up, or for an image.
    Present::TextureId texture(int id) const;
    Present::TextureId upload(const Image&);

    Present::Screen& m_screen;
    std::unordered_map<int, Present::TextureId> m_textures;
    int m_nextSurface { browser_ui::TextureCount };
    // The images up as textures, by serial, and what draws with them.
    struct Uploaded {
        Present::TextureId texture;
        bool used[kUses];
    };
    std::unordered_map<uint32_t, Uploaded> m_images;
    // The use the last list of page quads took.
    int m_pageUse { 0 };
    Projected m_projectedMaps { Projected::Faces };
    bool m_barFaces { true };
    bool m_secondMaps { true };
};

} // namespace BiscottiWeb
