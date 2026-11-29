// The book the 2D Mii holds: closed on the toolbar, open in the bookmark book, its cover the Mii's
// favorite color. Flat pieces, so Mii.cpp turns each into a flat quad.

#pragma once

#include "MiiMotion.h"

#include <cstdint>
#include <vector>

namespace BiscottiWeb {

struct MiiBookStyle {
    // The Mii's favorite color, 0 to 11. Anything else is 0, red, the way the 3D Mii's is.
    int favoriteColor { 0 };
    bool open { false };
    // How far a closed book has unfolded, 0 to 1, while the Mii carries it between the toolbar and
    // the book. 0 is closed and 1 is open, and open ignores it.
    float unfold { 0 };
};

// The colors a book is drawn in, each 0xrrggbb.
struct MiiBookColors {
    uint32_t cover;
    // The spine, the cover's color darker.
    uint32_t spine;
    uint32_t pages;
    // The ink on the pages and the cover's label.
    uint32_t ink;
    // A thin line around the whole book, so a white or yellow cover shows on the white toolbar.
    uint32_t outline;
};

MiiBookColors miiBookColors(int favoriteColor);

// Where the Mii's face is, in GamePad pixels, for the book to sit against.
struct MiiBookPlace {
    // The face's middle, and its width at rest.
    float faceX { 0 };
    float faceY { 0 };
    float faceWidth { 34 };
    // How much the pane the Mii stands at is scaled.
    float scaleX { 1 };
    float scaleY { 1 };
    // What the Mii turns about, with the pose's lift already in, and the pose.
    float pivotX { 0 };
    float pivotY { 0 };
    MiiPose pose;
};

// One flat piece, corners in the order top left, top right, bottom left, bottom right.
struct MiiBookPiece {
    float x[4] { };
    float y[4] { };
    uint32_t rgb { 0 };
};

// The pieces back to front.
std::vector<MiiBookPiece> miiBookPieces(const MiiBookStyle&, const MiiBookPlace&);

} // namespace BiscottiWeb
