// What BookmarkScreen.cpp links against that draws the Mii and the icons, which the touch check doesn't use.

#include "Mii.h"
#include "Shell.h"

namespace BiscottiWeb {

void emitMii(std::vector<Quad>&, const Image&, const PanePoint&, MiiPlace, MiiPose, const MiiBookStyle*) { }
void emitMiiFigure(std::vector<Quad>&, const MiiFigureQuad&, const PanePoint&) { }
void emitMiiForm(std::vector<Quad>&, const Image&, const PanePoint&, const MiiForm&, const MiiBookStyle*) { }
Image iconImage(const TabIcon&) { return Image(); }

} // namespace BiscottiWeb
