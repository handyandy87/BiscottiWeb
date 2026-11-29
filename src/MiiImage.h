// The account service's Mii picture, a TGA file, turned into what the shell draws. Plain C++, so the
// Mac tests run it.

#pragma once

#include <cstddef>
#include <cstdint>
#include <vector>

namespace BiscottiWeb {

// Straight RGBA, 4 bytes a pixel, rows packed from the top.
struct MiiPixels {
    int width { 0 };
    int height { 0 };
    std::vector<uint8_t> rgba;
};

// A true-color or grayscale TGA, plain or run-length, 8, 16, 24 or 32 bits a pixel, either row
// order. False for anything else, a color-mapped one or one cut short.
bool decodeTga(const uint8_t* data, size_t size, MiiPixels&);

// pixels shrunk to width by height, each pixel the average of what it covers, weighed by alpha so
// clear pixels don't darken the edges. Nothing grows: a side that's already smaller stays.
MiiPixels shrinkPixels(const MiiPixels&, int width, int height);

// Gives each clear pixel next to a visible one the visible ones' color, alpha left at 0, so a
// filtered draw doesn't pull the edge toward whatever color the clear pixels had.
void bleedEdges(MiiPixels&);

} // namespace BiscottiWeb
