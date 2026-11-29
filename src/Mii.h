// The console user's Mii as the shell draws it: the account service's picture of its face, where the
// console browser draws its 3D Mii.

#pragma once

#include "MiiBook.h"
#include "MiiMotion.h"
#include "Scene.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace BiscottiWeb {

// The toolbar's bookmarks button, head and shoulders, or the book's bottom left, where it's bigger
// and higher, reading.
enum class MiiPlace {
    Toolbar,
    Book,
};

// Adds the quad that draws picture for place, with the Mii standing at at: the toolbar's N_AnimMii,
// the bottom middle of the bookmarks button. pose turns it about its bottom middle and lifts it.
// With a book, the book goes in front of it and moves with it.
void emitMii(std::vector<Quad>&, const Image& picture, const PanePoint& at, MiiPlace, MiiPose pose = { },
    const MiiBookStyle* book = nullptr);

// The same with the Mii part way between the toolbar's place and the book's, as MiiMotion's form
// has it: the picture's size and height by the form, the book unfolding to match. book is null for
// none, and only its color is used.
void emitMiiForm(std::vector<Quad>&, const Image& picture, const PanePoint& at, const MiiForm&, const MiiBookStyle* book = nullptr);

// The 3D Mii's picture as the layer draws it: its texture's id in the layer, -1 for none, the size
// it's drawn at in GamePad pixels, and where the toolbar's N_AnimMii point sits in it.
struct MiiFigureQuad {
    int texture { -1 };
    float width { 0 };
    float height { 0 };
    float anchorX { 0 };
    float anchorY { 0 };
};

// Adds the quad that draws the 3D Mii's picture with its anchor at at, scaled the way at is.
void emitMiiFigure(std::vector<Quad>&, const MiiFigureQuad&, const PanePoint& at);

// The side the picture is kept at when it's read, so neither place magnifies it.
int miiKeptSide();

// What reading the Mii's picture found, for the log.
struct MiiRead {
    // The account's slot, 1 to 12, or 0 with no one signed in.
    int slot { 0 };
    // What GetMiiImageEx returned, and how many bytes it gave.
    int32_t result { 0 };
    size_t bytes { 0 };
    // Why there's no picture, empty when there is one.
    std::string failed;
    // From GetMiiEx, for the 3D Mii's body and colors, -1 when it gave nothing. Never logged.
    int female { -1 };
    int favoriteColor { -1 };
};

// The signed-in user's Mii picture from nn::act, decoded, once at start, at the size the 2D Mii
// draws it, and as the service gives it in full when asked for. False with no picture, and read
// says why.
bool readMii(Image&, MiiRead& read, Image* full = nullptr);

} // namespace BiscottiWeb
