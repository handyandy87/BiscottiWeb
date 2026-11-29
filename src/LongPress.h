// A touch held still long enough to be a long press: it stays within the slop of where it went
// down, on either axis, for the hold time. A touch that goes past the slop is a drag from then on
// and never fires, and one that fired lifts as nothing, not a tap. The GamePad gesture layer's,
// at the stock browser's 525 ms and 13 px.
#pragma once

#include "GamePadGestures.h"

namespace BiscottiWeb {

using Present::LongPress;

} // namespace BiscottiWeb
