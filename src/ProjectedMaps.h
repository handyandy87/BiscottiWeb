// How a button face's texture combine maps onto the screen's layer: which of its material's maps
// gets read across the screen and which warps it. Plain C++, so the Mac tests check it.

#pragma once

#include "BrowserUi.h"

#include <cstdint>

namespace BiscottiWeb {

// Which of a material's maps a quad reads across the screen and which warps it, for a combine that
// takes the color from map 1 projected over the whole layout: stage 0 replaces the color and
// multiplies the alpha, and a stage 1, if there is one, warps map 1 by map 2 and multiplies the
// alpha. Two stages are the button faces, one the disabled ones. Map 2 gets read at map 0's
// coordinates, which the faces' srts share. False for any other combine.
//
// The video player's and Image Preview's bars have the same faces with an add at stage 0 and a
// replace of the alpha at stage 1. Those add map 0's color to the projected one, which add is set
// for, and keep map 0's alpha times map 1's.
struct ProjectedMaps {
    int projected { -1 };
    int warp { -1 };
    int stages { 0 };
    bool add { false };
    // The projected map is a repeating pattern read at one texel to the screen's pixel, centered on
    // the screen, that multiplies the texel's color and alpha. See patternMaps().
    bool pattern { false };
};
inline bool projectedMaps(const browser_ui::Material& material, ProjectedMaps& maps)
{
    using browser_ui::Tev;
    maps = { };
    const auto& projection = material.projection;
    if (material.mapCount < 2 || material.texgen[1] != browser_ui::TexGen::OrthoProjection || !projection.fitLayout || projection.u
        || projection.v || projection.scaleU != 1 || projection.scaleV != 1)
        return false;
    if (material.tevCount < 1 || material.tevCount > 2 || material.tev[0].alpha != Tev::Modulate
        || (material.tev[0].rgb != Tev::Replace && material.tev[0].rgb != Tev::Add))
        return false;
    bool add = material.tev[0].rgb == Tev::Add;
    if (material.tevCount == 2) {
        if (material.tev[1].rgb != Tev::Indirect || (material.tev[1].alpha != Tev::Modulate && !(add && material.tev[1].alpha == Tev::Replace))
            || material.mapCount < 3)
            return false;
        // The player's faces read their third map across the layout too, which the layer's warp
        // can't, so those draw with no warp.
        if (material.texgen[2] == browser_ui::TexGen::Uv)
            maps.warp = 2;
        else if (!add || material.texgen[2] != browser_ui::TexGen::OrthoProjection)
            return false;
    }
    maps.add = add;
    maps.projected = 1;
    maps.stages = material.tevCount;
    return true;
}

// The spinner's tail has a second map, a small repeating pattern, with an ortho projection that
// isn't fit to the layout and a modulate at its one stage. The pattern doesn't scale with the
// ring: the stock capture's tail matches it at one texel to the screen's pixel on the TV and the
// GamePad both, centered on the screen. Other materials with this combine (the focus frame's, the
// TV progress bar's) aren't checked against a capture, so a scene asks for it. False for any other
// combine.
inline bool patternMaps(const browser_ui::Material& material, ProjectedMaps& maps)
{
    using browser_ui::Tev;
    maps = { };
    if (material.mapCount < 2 || material.texgen[1] != browser_ui::TexGen::OrthoProjection || material.projection.fitLayout)
        return false;
    if (material.tevCount != 1 || material.tev[0].rgb != Tev::Modulate || material.tev[0].alpha != Tev::Modulate)
        return false;
    if (material.maps[1].wrapU != browser_ui::Wrap::Repeat || material.maps[1].wrapV != browser_ui::Wrap::Repeat)
        return false;
    maps.projected = 1;
    maps.stages = 1;
    maps.pattern = true;
    return true;
}

// How a second map goes on a texel, one channel at a time. Matches Present::LayerCombine.
enum class SecondCombine : uint8_t { Modulate, Add, Subtract, Replace, Keep };

struct SecondMap {
    SecondCombine color { SecondCombine::Modulate };
    SecondCombine alpha { SecondCombine::Modulate };
};

// A combine whose one stage puts map 1, read at the pane's own texture coordinates through its own
// transform, on map 0: times it, added, taken away, or in place of it, color and alpha each. The
// load screen's dot mask, the tab strip's plus button, the page effects and the bookmark list's gap
// marker. False for any other combine, the curtain's indirect stage among them.
inline bool secondMap(const browser_ui::Material& material, SecondMap& second)
{
    using browser_ui::Tev;
    second = { };
    if (material.mapCount < 2 || material.texgen[0] != browser_ui::TexGen::Uv || material.texgen[1] != browser_ui::TexGen::Uv
        || material.tevCount != 1)
        return false;
    auto combine = [](Tev tev, SecondCombine& out) {
        switch (tev) {
        case Tev::Modulate:
            out = SecondCombine::Modulate;
            return true;
        case Tev::Add:
            out = SecondCombine::Add;
            return true;
        case Tev::Subtract:
            out = SecondCombine::Subtract;
            return true;
        case Tev::Replace:
            out = SecondCombine::Replace;
            return true;
        default:
            return false;
        }
    };
    return combine(material.tev[0].rgb, second.color) && combine(material.tev[0].alpha, second.alpha);
}

} // namespace BiscottiWeb
