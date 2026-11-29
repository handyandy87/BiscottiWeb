// MiiBook.h's pieces.

#include "MiiBook.h"

#include "MiiFigure.h"

#include <cmath>

namespace BiscottiWeb {

namespace {

constexpr uint32_t kPages = 0xf4f0e6;
constexpr uint32_t kInk = 0x8a8478;
constexpr uint32_t kOutline = 0x3c3c40;
constexpr float kPi = 3.14159265358979323846f;

// Face widths the book's measures were made at, the toolbar's and the book view's.
constexpr float kToolbarFace = 34;
constexpr float kBookFace = 48;

uint32_t shade(uint32_t rgb, float by)
{
    auto channel = [&](int shift) { return static_cast<uint32_t>(((rgb >> shift) & 0xff) * by + 0.5f) & 0xff; };
    return channel(16) << 16 | channel(8) << 8 | channel(0);
}

// Pieces in a book's own pixels, x right and y down from its middle at the face's width the measures
// were made at, then turned by tilt and carried to the face.
class Builder {
public:
    Builder(const MiiBookPlace& place, float faceMeasure, float right, float down, float tilt)
        : m_place(place)
        , m_unit(place.faceWidth / faceMeasure)
        , m_right(right)
        , m_down(down)
        , m_cos(std::cos(tilt * kPi / 180))
        , m_sin(std::sin(tilt * kPi / 180))
    {
        float turn = place.pose.angle * kPi / 180;
        m_poseCos = std::cos(turn);
        m_poseSin = std::sin(turn);
    }

    // A piece with its four corners given, each x then y, in the order of MiiBookPiece.
    void add(uint32_t rgb, const float (&c)[8])
    {
        MiiBookPiece piece;
        piece.rgb = rgb;
        for (int corner = 0; corner < 4; ++corner) {
            float x = c[corner * 2] * m_cos - c[corner * 2 + 1] * m_sin;
            float y = c[corner * 2] * m_sin + c[corner * 2 + 1] * m_cos;
            float px = m_place.faceX + (m_right + x) * m_unit * m_place.scaleX;
            float py = m_place.faceY + (m_down + y) * m_unit * m_place.scaleY;
            float dx = px - m_place.pivotX;
            float dy = py - m_place.pivotY;
            piece.x[corner] = m_place.pivotX + dx * m_poseCos - dy * m_poseSin;
            piece.y[corner] = m_place.pivotY + dx * m_poseSin + dy * m_poseCos;
        }
        m_pieces.push_back(piece);
    }

    void box(uint32_t rgb, float left, float top, float right, float bottom)
    {
        add(rgb, { left, top, right, top, left, bottom, right, bottom });
    }

    std::vector<MiiBookPiece> take() { return std::move(m_pieces); }

private:
    MiiBookPlace m_place;
    float m_unit;
    float m_right;
    float m_down;
    float m_cos;
    float m_sin;
    float m_poseCos { 1 };
    float m_poseSin { 0 };
    std::vector<MiiBookPiece> m_pieces;
};

// A book standing up on the toolbar, 15 by 18, cover to the viewer with its pages showing along the
// right and bottom, a spine down the left and a label.
void closedBook(Builder& b, const MiiBookColors& colors)
{
    constexpr float w = 7.5f;
    constexpr float h = 9;
    b.box(colors.outline, -w - 1, -h - 1, w + 1, h + 1);
    b.box(kPages, -w, -h, w, h);
    b.box(colors.cover, -w, -h, w - 2, h - 1.5f);
    b.box(colors.spine, -w, -h, -w + 2.5f, h - 1.5f);
    b.box(kPages, -w + 5, -h + 3, w - 4, -h + 7);
}

// A book open, 44 by 26, its two pages a little lower at the spine and a cover's width of color around
// them, three lines of print on each.
void openBook(Builder& b, const MiiBookColors& colors)
{
    constexpr float w = 22;
    constexpr float h = 13;
    b.box(colors.outline, -w - 1.5f, -h - 1.5f, w + 1.5f, h + 1.5f);
    b.box(colors.cover, -w - 0.5f, -h - 0.5f, w + 0.5f, h + 0.5f);
    b.add(kPages, { -w + 1, -h + 1.5f, -0.5f, -h + 3, -w + 1, h - 1, -0.5f, h - 0.5f });
    b.add(kPages, { 0.5f, -h + 3, w - 1, -h + 1.5f, 0.5f, h - 0.5f, w - 1, h - 1 });
    b.box(colors.spine, -0.5f, -h + 2.5f, 0.5f, h);
    for (int line = 0; line < 3; ++line) {
        float y = -h + 6.5f + line * 4;
        b.add(kInk, { -w + 4, y, -4, y + 0.5f, -w + 4, y + 1.5f, -4, y + 2 });
        b.add(kInk, { 4, y + 0.5f, w - 4, y, 4, y + 2, w - 4, y + 1.5f });
    }
}

float between(float from, float to, float by)
{
    return from + (to - from) * by;
}

// The book part way between the two: the same cover growing from the closed book's size to the open
// one's, its pages swinging out from the right edge to a spread on both sides of the spine, and the
// book moving from the face's lower right to under its chin.
void unfoldingBook(Builder& b, const MiiBookColors& colors, float by)
{
    float w = between(7.5f, 22, by);
    float h = between(9, 13, by);
    float edge = between(1, 1.5f, by);
    b.box(colors.outline, -w - edge, -h - edge, w + edge, h + edge);
    if (by < 0.5f) {
        float pages = 2 * (1 - 2 * by);
        b.box(kPages, -w, -h, w, h);
        b.box(colors.cover, -w, -h, w - pages, h - 1.5f * (1 - 2 * by));
        b.box(colors.spine, -w, -h, -w + 2.5f * (1 - 2 * by) + 0.5f, h - 1.5f * (1 - 2 * by));
        return;
    }
    b.box(colors.cover, -w, -h, w, h);
    float spread = 2 * by - 1;
    float inset = between(1.5f, 1, spread);
    b.add(kPages, { -w + inset, -h + between(2, 1.5f, spread), -0.5f * spread, -h + 3 * spread + 2 * (1 - spread), -w + inset, h - inset, -0.5f * spread, h - 0.5f * spread - inset * (1 - spread) });
    b.add(kPages, { 0.5f * spread, -h + 3 * spread + 2 * (1 - spread), w - inset, -h + between(2, 1.5f, spread), 0.5f * spread, h - 0.5f * spread - inset * (1 - spread), w - inset, h - inset });
    b.box(colors.spine, -0.5f * spread, -h + 2.5f * spread, 0.5f * spread, h);
}

} // namespace

MiiBookColors miiBookColors(int favoriteColor)
{
    uint32_t cover = miiFavoriteColor(favoriteColor);
    return { cover, shade(cover, 0.7f), kPages, kInk, kOutline };
}

std::vector<MiiBookPiece> miiBookPieces(const MiiBookStyle& style, const MiiBookPlace& place)
{
    MiiBookColors colors = miiBookColors(style.favoriteColor);
    if (style.open) {
        // Under the chin and a little to the right, tilted the way it's held.
        Builder builder(place, kBookFace, 6, 28, -5);
        openBook(builder, colors);
        return builder.take();
    }
    if (style.unfold > 0 && style.unfold < 1) {
        // Carried from the toolbar's spot to the book's, the face measure going with it.
        float by = style.unfold;
        Builder builder(place, between(kToolbarFace, kBookFace, by), between(20, 6, by), between(17, 28, by), between(8, -5, by));
        unfoldingBook(builder, colors, by);
        return builder.take();
    }
    if (style.unfold >= 1) {
        Builder builder(place, kBookFace, 6, 28, -5);
        openBook(builder, colors);
        return builder.take();
    }
    // At the face's lower right, standing a little off true.
    Builder builder(place, kToolbarFace, 20, 17, 8);
    closedBook(builder, colors);
    return builder.take();
}

} // namespace BiscottiWeb
