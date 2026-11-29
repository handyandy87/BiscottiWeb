// UniversalPanes, the spare panes the browser clones for pictures and text it places itself. A
// picture code draws takes one of its pictures' materials, so it carries that picture's blend.

#pragma once

#include "BrowserUi.h"
#include "PaneBlend.h"

namespace BiscottiWeb {

// The material of a spare picture, null when the layout isn't packaged.
const browser_ui::Material* spareMaterial(SparePane);

} // namespace BiscottiWeb
