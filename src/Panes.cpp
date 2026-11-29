#include "Panes.h"

#include "UniversalPanes.h"

namespace BiscottiWeb {

const browser_ui::Material* spareMaterial(SparePane pane)
{
    namespace U = browser_ui::UniversalPanes;
    int id = U::P_Default;
    if (pane == SparePane::DirectAlpha)
        id = U::P_DirectAlpha;
    else if (pane == SparePane::PremultipliedAlpha)
        id = U::P_PremultipliedAlpha;
    int material = U::kLayout.panes[id].material;
    return material >= 0 ? &U::kLayout.materials[material] : nullptr;
}

} // namespace BiscottiWeb
