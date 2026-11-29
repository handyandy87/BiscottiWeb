// The console browser's layouts from reference/browser-ui, as quads for the GPU: a layout from the
// header generated for it, its animations applied at any frame, its part panes placing the layouts
// they name, and each picture, window piece and text as a textured quad with its material's tint,
// blend and alpha test, placed the way the kit's spec says. Text is the console's font drawn with
// Cairo into an image of its own, done again only when the text or its look changes, with its
// shadow drawn the same way under it where the layout gives one. Button faces take their color
// from a second map projected over the screen, the way the console's texture combine does; other
// combines draw their first map alone.

#pragma once

#include "BrowserUi.h"
#include "ProjectedMaps.h"
#include "PaneTransform.h"

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace BiscottiWeb {

// RGBA, 4 bytes a pixel, rows packed: a page's icon, or a text drawn for a quad. serial is
// different for every image made, so whatever keeps a copy on the GPU can tell a new one from one it
// has. Straight unless premultiplied, where red, green and blue are already times alpha.
struct Image {
    int width { 0 };
    int height { 0 };
    std::vector<uint8_t> rgba;
    uint32_t serial { 0 };
    bool premultiplied { false };
};

// A serial no image has had yet. On the thread that drives the page, like everything that makes
// images.
uint32_t newImageSerial();

// One quad for the GPU, in screen pixels, its corners left top, right top, left bottom and right
// bottom. Its color is mix(black, white, texel) times the corner's color, blended onto what's under
// it by its material's blend, alpha over for one without, and kept only where its alpha passes the
// material's alpha test.
struct Quad {
    // A browser_ui texture, or an image of the app's; neither for a flat color.
    int texture { -1 };
    const Image* image { nullptr };
    float x[4] { };
    float y[4] { };
    float u[4] { };
    float v[4] { };
    float color[4][4] { };
    float black[4] { };
    float white[4] { };
    browser_ui::Wrap wrapU { browser_ui::Wrap::Clamp };
    browser_ui::Wrap wrapV { browser_ui::Wrap::Clamp };
    bool linear { true };
    const browser_ui::Material* material { nullptr };
    // A browser_ui texture read at the pixel's place on the screen whose color stands in for the
    // texel's, moved by warp's red and green, read at u, v, less a half times the warp scale. -1 for
    // none. See projectedMaps().
    int projected { -1 };
    browser_ui::Wrap projectedWrapU { browser_ui::Wrap::Clamp };
    browser_ui::Wrap projectedWrapV { browser_ui::Wrap::Clamp };
    int warp { -1 };
    float warpScaleU { 0 };
    float warpScaleV { 0 };
    // The material's combine stages: 2 for the faces with a warp, 1 for the disabled ones.
    int projectedStages { 0 };
    // The projected color goes on the texel's color instead of replacing it.
    bool projectedAdd { false };
    // The projected map multiplies the texel, read one texel to the screen's pixel, repeating, with
    // its width in pixels in projectedTile. See patternMaps().
    bool projectedPattern { false };
    float projectedTile { 0 };
    // A pattern turned and moved by its map's transform, see Present::LayerQuad::projectedMatrix.
    float projectedMatrix[6] { 1, 0, 0, 0, 1, 0 };
    // Map 1 read at u2, v2 through its own transform and put on the texel as second says, its
    // texture in projected. See secondMap().
    bool secondCoords { false };
    float u2[4] { };
    float v2[4] { };
    SecondMap second;
};

// Where a pane's origin point is, which its children and a part's layout are placed from, and how
// it's scaled there.
struct PanePoint {
    float x { 0 };
    float y { 0 };
    float scaleX { 1 };
    float scaleY { 1 };
};

// Where a pane lands, in whole pixels, as it's drawn, rotation left out.
struct PaneRect {
    int x { 0 };
    int y { 0 };
    int width { 0 };
    int height { 0 };
    bool contains(int px, int py) const { return px >= x && px < x + width && py >= y && py < y + height; }
};

// The packaged layout with that name, the first where two share it, or null for one the app
// doesn't package.
const browser_ui::Layout* findLayout(const char* name);

// One layout, with its own copy of everything its animations change.
class Scene {
public:
    explicit Scene(const browser_ui::Layout&);
    ~Scene();

    const browser_ui::Layout& layout() const { return m_layout; }

    // Puts the panes and materials back as the layout has them at rest, parts included. Texts,
    // images and attached scenes stay.
    void reset();
    // Applies an animation's tracks at frame, or at its last frame for a negative one, to the panes
    // of group, or to every pane for a negative group. Each animation changes only what its tracks
    // name, so poses add up until reset().
    void animate(int animation, float frame = -1, int group = -1);
    // The same, but only the tracks of the panes listed, and of the materials they own, for an
    // animation that covers several buttons when one of them is meant.
    void animate(int animation, float frame, const std::vector<int>& panes);
    // The text a text pane draws, which is nothing until it's given some.
    void setText(int pane, std::string text);
    // The part of its font's size a text pane draws at, 1 until it's given another. It stays
    // through reset().
    void setTextSize(int pane, float fraction);
    // How wide text is in a text pane's font at the size it draws at, unscaled.
    float textWidth(int pane, const std::string& text) const;
    void setVisible(int pane, bool visible);
    // A pane's width as posed, and a new one, which holds until reset() or an animation sets it.
    float width(int pane) const;
    void setWidth(int pane, float width);
    // The same for its height.
    float height(int pane) const;
    void setHeight(int pane, float height);
    // And its turn in degrees, which goes the way rotations do in the layouts.
    void setRotation(int pane, float degrees);
    // The same for how far along x its origin point sits from its parent's.
    float x(int pane) const;
    void setX(int pane, float x);
    // And along y, the way the layout's tracks give it.
    float y(int pane) const;
    void setY(int pane, float y);
    // And for how it's scaled across.
    float scaleX(int pane) const;
    // A pane's turn about its x axis in degrees as posed, from the layout's rot_x tracks.
    float rotationX(int pane) const;
    void setScaleX(int pane, float scale);
    // A pane's own alpha as posed, 0 to 255, before its parents'.
    float alpha(int pane) const;
    // An image a picture pane draws in place of its material's first texture, the way the texture
    // would be drawn, or with UniversalPanes' premultiplied picture's blend for a premultiplied
    // image on a pane that blends alpha over. Null goes back to the texture. The image has to stay while quads from the
    // scene are in use.
    void setImage(int pane, const Image*);
    // The scene a part pane draws, null for a pane that isn't a part or names a layout the app
    // doesn't package.
    Scene* part(int pane);
    // Other scenes drawn at a pane's origin point after the pane and before its children, each
    // moved along x by its offset, the way a part pane draws its layout. They have to stay while
    // this scene emits them. They stay attached through reset().
    struct Attached {
        Scene* scene;
        float offsetX;
    };
    void attach(int pane, std::vector<Attached>);
    // Whether the materials with a repeating pattern map, the spinner's tail, quad that map as a
    // pattern. Off to start with, and not passed on to parts.
    void setPatternMaps(bool on) { m_patternMaps = on; }

    // Where a pane lands with the layout's root pane at originX, originY.
    PaneRect paneRect(int pane, float originX, float originY) const;
    // The same with the root at a point that scales it, like a part pane's origin().
    PaneRect paneRect(int pane, const PanePoint&) const;
    // Where a pane's origin point is with the layout's root pane at originX, originY. For a part
    // pane, that's where its layout's root goes, at the scale; the layout's own scene holds the magnify.
    PanePoint origin(int pane, float originX, float originY) const;
    // Adds the quads that draw the layout with its root pane at originX, originY, in the order they
    // draw. The root sits at the canvas's center in every layout, so a layout drawn on a canvas its
    // own size goes at half that size. The quads point at the scene's texts and the images it was
    // given, so they're good until the scene changes.
    void emit(std::vector<Quad>&, float originX, float originY);

    // While a hold is up, a text is drawn at no less than its unscaled size and an image already
    // drawn at least that big, in the same shape, for the same text and colors stands in at any
    // smaller scale, so a scale animation moves the quad and doesn't draw the text again each
    // frame. setTextHoldEnabled(false) keeps holds from doing anything.
    class TextHold {
    public:
        explicit TextHold(bool on = true);
        ~TextHold();
        TextHold(const TextHold&) = delete;
        TextHold& operator=(const TextHold&) = delete;

    private:
        bool m_on;
    };
    static void setTextHoldEnabled(bool on);
    // How many texts have been drawn into images so far, for counting what a frame costs.
    static unsigned long textRasters();

private:
    // What animations change of a pane, kept as floats the way the tracks give them. A text pane's
    // top corners hold its top color and its bottom ones its bottom color.
    struct PaneState {
        float x, y, rotX, rotY, rotZ, scaleX, scaleY, width, height, alpha;
        bool visible;
        float vertexColors[4][4];
    };
    struct MapState {
        int texture;
        float u, v, rot, scaleU, scaleV;
    };
    struct MaterialState {
        float black[4];
        float white[4];
        MapState maps[3];
    };
    // A pane's basis, with the alpha it hands its children and whether it shows.
    struct Placement : Basis {
        float alpha { 1 };
        bool visible { true };
    };
    // A text drawn into an image, and what it was drawn from, with its shadow's image where it has
    // one.
    struct TextImage {
        std::string text;
        int width { 0 };
        int height { 0 };
        float size { 0 };
        float colors[3][4] { };
        std::unique_ptr<Image> image;
        float shadowColors[2][4] { };
        std::unique_ptr<Image> shadow;
    };

    Scene(const browser_ui::Layout&, int depth);

    // Applies an animation's tracks to the panes wanted, all of them for an empty list.
    void animateWhere(int animation, float frame, const std::vector<bool>& wanted);
    Placement placeOf(int pane, float originX, float originY, float scaleX = 1, float scaleY = 1) const;
    Placement child(const Placement& parent, int pane) const;
    PaneRect rectOf(int pane, const Placement&) const;
    // A pane's width and height as drawn: as posed, times this scene's magnify when the pane is
    // one it resizes.
    float drawnWidth(int pane) const;
    float drawnHeight(int pane) const;
    // A rect in the pane's own pixels, from its origin, onto the screen as a quad's corners.
    void corners(const Placement&, float left, float top, float width, float height, Quad&) const;
    void emitPane(std::vector<Quad>&, int pane, const Placement& parent);
    void emitPicture(std::vector<Quad>&, int pane, const Placement&, float alpha);
    void emitWindow(std::vector<Quad>&, int pane, const Placement&, float alpha);
    void emitText(std::vector<Quad>&, int pane, const Placement&, float alpha);
    // The material's projected and warp maps onto the quad, when its combine has them.
    void projectMaps(int material, Quad&) const;
    // A second map's coordinates from the corners' before map 0's transform.
    void secondCoords(int material, const float us[4], const float vs[4], Quad&) const;

    const browser_ui::Layout& m_layout;
    int m_depth;
    // The magnify of the part pane this scene is the layout of, which resizes the panes the layout
    // flags and leaves the rest.
    float m_magnifyX { 1 };
    float m_magnifyY { 1 };
    int m_root { 0 };
    std::vector<std::vector<int>> m_children;
    std::vector<PaneState> m_panes;
    std::vector<MaterialState> m_materials;
    std::vector<std::string> m_texts;
    std::vector<float> m_textSizes;
    std::vector<TextImage> m_textImages;
    std::vector<const Image*> m_images;
    std::vector<std::vector<Attached>> m_attached;
    bool m_patternMaps { false };
    std::vector<std::unique_ptr<Scene>> m_parts;
    std::vector<bool> m_partsMade;
};

} // namespace BiscottiWeb
