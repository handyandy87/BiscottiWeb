// The toolbar Mii as one mesh for the GPU: the body and the closed book from MiiBodyFiles in one
// vertex and index buffer, each vertex naming its matrix in one palette, and the account's face
// picture as a quad on the head bone. Each frame gives the palette, the face's corners and the
// projection as the shader's uniforms, checked before they go anywhere near the GPU. Plain C++, so
// the Mac tests run it.

#pragma once

#include "MiiBodyFiles.h"

#include <cstdint>
#include <string>
#include <vector>

namespace BiscottiWeb {

// Matrices one frame may use, three vec4 uniforms each. A file that needs more isn't drawn.
constexpr int kMiiFigureMaxMatrices = 64;

// What a vertex is colored by: the Mii's favorite color (shirt and the book's cover), the pants,
// the book's pages and its spine, and the face picture.
enum class MiiFigurePaint : uint8_t {
    Favorite,
    Pants,
    Pages,
    Spine,
    Face,
};
constexpr int kMiiFigurePaints = 5;

// 40 bytes, big endian floats as the GPU reads them on the console. extra is the palette entry,
// the paint, and the face picture's u and v.
struct MiiFigureVertex {
    float position[3];
    float normal[3];
    float extra[4];
};

// FFL's twelve favorite colors as 0xRRGGBB, red first, the order FFLStoreData's color field counts.
uint32_t miiFavoriteColor(int index);

// The body and favorite color from bytes 0x18 and 0x19 of a Mii's FFLStoreData, a little-endian
// word on the console too: the gender in bit 0 and the favorite color in bits 10 to 13. wut's
// bitfields read it the other way round.
struct MiiBodyBits {
    bool female { false };
    int favoriteColor { 0 };
};
MiiBodyBits miiBodyBits(uint8_t low, uint8_t high);

// Where the figure goes on the GamePad, in its pixels: scale pixels a model unit, the face
// picture's side in model units, and the model's height at the toolbar's N_AnimMii point. On the
// console's files the body stands from y 0 to 12 and the head bone is near y 10.9, so the
// defaults show head and shoulders over the bookmarks button the way the stock browser does, with
// the face as wide as the 2D Mii's.
struct MiiFigureFit {
    float scale { 7.7f };
    float faceSide { 5.5f };
    float anchorY { 10.0f };
    // How far the face picture's bottom edge sits below the head bone, in model units, which puts
    // the chin, not the collar under it, on the bone.
    float faceDrop { 0.8f };
};

// "7.7,5.5,10" or "7.7,5.5,10,0.8" in env.txt's BISCOTTI_WEB_MII3D_FIT. False, leaving fit alone,
// for anything else.
bool parseMiiFigureFit(const char* text, MiiFigureFit&);

// The offscreen picture: its size in pixels, drawn on the GamePad at half that, and where the
// anchor sits in it, in GamePad pixels from its top left.
struct MiiFigureView {
    int width { 256 };
    int height { 256 };
    float anchorX { 64 };
    float anchorY { 112 };
    int shownWidth() const { return width / 2; }
    int shownHeight() const { return height / 2; }
};

// One frame's uniforms, in the vertex shader's order: view (2 vec4), paints (5 vec4), then the
// palette, 3 vec4 a matrix.
struct MiiFigureUniforms {
    float view[8] { };
    float paints[kMiiFigurePaints * 4] { };
    float palette[kMiiFigureMaxMatrices * 12] { };
    int matrices { 0 };
};

class MiiFigureMesh {
public:
    // The mesh from loaded files. False with a reason when it can't be drawn: too many matrices,
    // more vertices than 16-bit indices reach, or shapes that don't check out.
    bool build(const MiiBodyFiles&, std::string& reason);
    bool build(const BfresModel& body, const BfresModel& book, std::string& reason);
    // With the open book too, whose bones a pose fills only while it shows. An empty one is left out.
    bool build(const BfresModel& body, const BfresModel& book, const BfresModel& openBook, std::string& reason);

    const std::vector<MiiFigureVertex>& vertices() const { return m_vertices; }
    const std::vector<uint16_t>& indices() const { return m_indices; }
    // The first meshIndexCount() are the body and the book, which the outline pass draws, and the
    // face's two triangles come after them.
    uint32_t meshIndexCount() const { return m_meshIndices; }
    // The face's four vertices, last in the buffer, which each frame rewrites.
    uint32_t faceFirstVertex() const { return m_faceFirst; }
    int matrices() const { return static_cast<int>(m_sources.size()); }
    // Bytes the mesh keeps on the CPU.
    size_t bytes() const;

    // A frame's uniforms and face corners from pose. False with a reason, leaving the GPU's copy
    // alone, when a matrix isn't finite or there are more than kMiiFigureMaxMatrices.
    bool frame(const MiiBodyFiles::Pose&, const MiiFigureFit&, const MiiFigureView&, uint32_t favorite, MiiFigureUniforms&,
        MiiFigureVertex face[4], std::string& reason) const;

private:
    // Where each palette entry comes from in a pose.
    enum class Source : uint8_t { BodySlot, BodyBone, BookBone, OpenBookBone, Identity };
    struct Entry {
        Source source;
        uint16_t index;
    };
    int entryFor(Source, int index);
    bool buildParts(const BfresModel& body, const BfresModel& book, const BfresModel& openBook, std::string& reason);

    std::vector<MiiFigureVertex> m_vertices;
    std::vector<uint16_t> m_indices;
    std::vector<Entry> m_sources;
    uint32_t m_meshIndices { 0 };
    uint32_t m_faceFirst { 0 };
    int m_identity { -1 };
};

// When the figure plays what, from the shell's events: Wait from the moment it shows, ReadBookMark
// from the bookmarks button, held while the book is open, and Wait again once it closes.
class MiiFigureScript {
public:
    // The figure came onto the screen, or went off it.
    void shown(bool on, double now);
    void bookButton(double now);
    void bookClosed(double now);
    const MiiBodySequence& sequence() const { return m_sequence; }
    bool showing() const { return m_shown; }

private:
    MiiBodySequence m_sequence;
    bool m_shown { false };
    bool m_reading { false };
};

} // namespace BiscottiWeb
