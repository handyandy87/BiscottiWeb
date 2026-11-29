#include "PageShadow.h"

#include "DropShadowDrc.h"
#include "DropShadowTv.h"

namespace BiscottiWeb {

PageShadow::PageShadow()
    : m_drc(browser_ui::DropShadowDrc::kLayout)
    , m_tv(browser_ui::DropShadowTv::kLayout)
{
}

bool PageShadow::emit(std::vector<Quad>& quads, bool tv, const Box& box, int pageWidth, int pageHeight, int screenWidth, int screenHeight)
{
    Scene& scene = tv ? m_tv : m_drc;
    int window = tv ? static_cast<int>(browser_ui::DropShadowTv::W_DropShadow) : static_cast<int>(browser_ui::DropShadowDrc::W_DropShadow);
    const auto& layout = tv ? browser_ui::DropShadowTv::kLayout : browser_ui::DropShadowDrc::kLayout;
    ShadowPlace place;
    double frame = shadowFrame(layout.windows[layout.panes[window].window].frameSize[0], layout.width, screenWidth);
    if (!placeShadow(box, pageWidth, pageHeight, screenWidth, screenHeight, frame, place))
        return false;
    scene.reset();
    scene.setWidth(window, static_cast<float>(place.width));
    scene.setHeight(window, static_cast<float>(place.height));
    scene.emit(quads, static_cast<float>(place.left), static_cast<float>(place.top));
    return true;
}

} // namespace BiscottiWeb
