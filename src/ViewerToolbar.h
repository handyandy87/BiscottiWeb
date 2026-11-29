// ToolbarIv posed for Image Preview: where its bar is and which buttons are dimmed or pressed.
#pragma once

#include "ImagePreview.h"
#include "Scene.h"
#include "StateMotion.h"

#include <functional>
#include <optional>

namespace BiscottiWeb {

// The bar slides in at the bottom over inFrame frames, then BtoT and TtoB carry it between the
// edges (moveFrame into that move, or negative at rest). At the top it rests on FrameInT's last
// frame, and the display icons take BtoT's end there and TtoB's at the bottom, since the frame
// animations don't swap them. A button that isn't enabled gets Invalid, and the pressed one
// SelectB or SelectT. With a motion, each button plays what it says instead: Select while it's
// held, then Decide or Unselect, or KeyDecide for a GamePad button. A frame of outFrame or more
// takes the bar out over FrameOut.
void poseViewerToolbar(Scene& toolbar, bool top, double moveFrame, float inFrame, ViewerButton pressed, const std::function<bool(ViewerButton)>& enabled,
    const PressMotion* motion = nullptr, double now = 0, float outFrame = -1);

} // namespace BiscottiWeb
