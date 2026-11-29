// The soft shadow around the page on both screens, DropShadowDrc and DropShadowTv, placed by
// PageShadowModel.h. It goes under the rest of the page's overlay and the bars, so the bars cover
// the part of the halo past the page's top and bottom.

#pragma once

#include "PageShadowModel.h"
#include "Scene.h"

namespace BiscottiWeb {

class PageShadow {
public:
    PageShadow();

    // Adds the shadow's quads for the screen whose page box is box, drawn for a page of pageWidth by
    // pageHeight on a screen of screenWidth by screenHeight. False when none of it shows.
    bool emit(std::vector<Quad>&, bool tv, const Box& box, int pageWidth, int pageHeight, int screenWidth, int screenHeight);

private:
    Scene m_drc;
    Scene m_tv;
};

} // namespace BiscottiWeb
