// MiiBook: the cover is the Mii's favorite color for each of the 12, a color that isn't one of them is
// red, the closed and the open book are different pieces, and the book follows the face's scale and pose.
//
//   mii-book-test

#include "../src/MiiBook.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

using namespace BiscottiWeb;

namespace {

int failures = 0;

void check(bool ok, const std::string& what)
{
    if (!ok) {
        std::printf("FAIL %s\n", what.c_str());
        ++failures;
    }
}

// The 12 favorite colors in the order the Mii's data numbers them, written out again here.
constexpr uint32_t kColors[12] = {
    0xd21e14, 0xff6e19, 0xffd820, 0x78d220, 0x00782d, 0x0a48b4,
    0x3caade, 0xf55a7d, 0x7328ad, 0x483818, 0xe0e0e0, 0x181814,
};

bool has(const std::vector<MiiBookPiece>& pieces, uint32_t rgb)
{
    return std::any_of(pieces.begin(), pieces.end(), [&](const MiiBookPiece& piece) { return piece.rgb == rgb; });
}

struct Extent {
    float left { 1e9f };
    float right { -1e9f };
    float top { 1e9f };
    float bottom { -1e9f };
};

Extent extent(const std::vector<MiiBookPiece>& pieces)
{
    Extent out;
    for (const auto& piece : pieces) {
        for (int corner = 0; corner < 4; ++corner) {
            out.left = std::min(out.left, piece.x[corner]);
            out.right = std::max(out.right, piece.x[corner]);
            out.top = std::min(out.top, piece.y[corner]);
            out.bottom = std::max(out.bottom, piece.y[corner]);
        }
    }
    return out;
}

MiiBookPlace toolbarPlace()
{
    MiiBookPlace place;
    place.faceX = 400;
    place.faceY = 400;
    place.faceWidth = 34;
    place.pivotX = 400;
    place.pivotY = 428;
    return place;
}

} // namespace

int main()
{
    for (int index = 0; index < 12; ++index) {
        std::string label = "color " + std::to_string(index);
        MiiBookColors colors = miiBookColors(index);
        check(colors.cover == kColors[index], label + ": cover");
        for (int shift = 0; shift <= 16; shift += 8)
            check((colors.spine >> shift & 0xff) <= (colors.cover >> shift & 0xff), label + ": spine isn't lighter than the cover");
        for (bool open : { false, true }) {
            auto pieces = miiBookPieces({ index, open }, toolbarPlace());
            check(has(pieces, kColors[index]), label + (open ? ": open" : ": closed") + " book has the cover color");
            for (int other = 0; other < 12; ++other) {
                if (other != index && kColors[other] != colors.spine && kColors[other] != colors.pages)
                    check(!has(pieces, kColors[other]), label + ": no cover color of color " + std::to_string(other));
            }
        }
    }
    check(miiBookColors(-1).cover == kColors[0] && miiBookColors(12).cover == kColors[0] && miiBookColors(99).cover == kColors[0],
        "a color that isn't one of the 12 is red");

    auto closed = miiBookPieces({ 5, false }, toolbarPlace());
    auto open = miiBookPieces({ 5, true }, toolbarPlace());
    check(!closed.empty() && !open.empty() && closed.size() != open.size(), "the closed and open books are different pieces");
    check(closed.front().rgb == miiBookColors(5).outline && open.front().rgb == miiBookColors(5).outline, "the outline is drawn first");

    // The closed book sits at the face's lower right, inside the button below it (the face's middle is
    // 28 above the button's bottom at 428), and the open one under the chin.
    Extent shut = extent(closed);
    check(shut.left > 400 && shut.right < 400 + 34 && shut.top > 400 && shut.bottom < 432, "the closed book is at the face's lower right");
    Extent spread = extent(open);
    check(spread.right - spread.left > shut.right - shut.left, "the open book is wider than the closed one");

    // The face twice the size, with the pane scaled to match, gives the book twice the size.
    MiiBookPlace big = toolbarPlace();
    big.scaleX = big.scaleY = 2;
    Extent doubled = extent(miiBookPieces({ 5, false }, big));
    check(std::fabs((doubled.right - doubled.left) - 2 * (shut.right - shut.left)) < 0.5f, "the book scales with the pane");

    // Lift moves the pieces up with the face's middle and pivot, so nothing else changes.
    MiiBookPlace lifted = toolbarPlace();
    lifted.pose.lift = 3;
    lifted.faceY -= 3;
    lifted.pivotY -= 3;
    Extent up = extent(miiBookPieces({ 5, false }, lifted));
    check(std::fabs(up.top - (shut.top - 3)) < 0.01f && std::fabs(up.left - shut.left) < 0.01f, "lift raises the book");

    // A turn about the pivot moves the book along with the face, and the pivot itself stays.
    MiiBookPlace turned = toolbarPlace();
    turned.pose.angle = 3;
    Extent leaned = extent(miiBookPieces({ 5, false }, turned));
    check(std::fabs(leaned.left - shut.left) > 0.1f || std::fabs(leaned.top - shut.top) > 0.1f, "a turn moves the book");
    check(std::fabs(leaned.right - leaned.left - (shut.right - shut.left)) < 1.5f, "a turn doesn't stretch the book");

    // Part way open, the book is between the closed one and the open one in size, and the ends are theirs.
    Extent fullyOpen = extent(miiBookPieces({ 5, true }, toolbarPlace()));
    float shutWidth = shut.right - shut.left;
    float openWidth = fullyOpen.right - fullyOpen.left;
    float lastWidth = shutWidth;
    for (float by : { 0.1f, 0.3f, 0.5f, 0.7f, 0.9f }) {
        auto pieces = miiBookPieces({ 5, false, by }, toolbarPlace());
        Extent part = extent(pieces);
        float width = part.right - part.left;
        check(width > lastWidth - 0.01f && width < openWidth + 0.5f, "an unfolding book grows to " + std::to_string(by));
        check(has(pieces, miiBookColors(5).cover) && pieces.front().rgb == miiBookColors(5).outline, "an unfolding book keeps its color " + std::to_string(by));
        lastWidth = width;
    }
    check(miiBookPieces({ 5, false, 0 }, toolbarPlace()).size() == closed.size(), "unfold 0 is the closed book");
    check(miiBookPieces({ 5, false, 1 }, toolbarPlace()).size() == open.size(), "unfold 1 is the open book");

    if (failures)
        return 1;
    std::printf("mii-book-test: ok\n");
    return 0;
}
