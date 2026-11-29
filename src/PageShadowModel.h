// The drop shadow around the page, DropShadowDrc and DropShadowTv: where its window goes on each
// screen and whether any of it shows. Plain numbers, so the Mac checks it.

#pragma once

#include "ScrollMath.h"

namespace BiscottiWeb {

// The shadow's window on a screen: its middle, its top left corner and its size, which is the
// page's with the layout's frame added on every side. W_DropShadow's origin is its top left corner,
// so that's where the layout gets emitted.
struct ShadowPlace {
    double x { 0 };
    double y { 0 };
    double left { 0 };
    double top { 0 };
    double width { 0 };
    double height { 0 };
};

// The layouts' frames are drawn for a screen their canvas wide, 25 px on the GamePad's 854 and 50 on
// the TV's 1280, so a screen of another width gets the frame at its own scale.
inline double shadowFrame(double layoutFrame, double layoutCanvasWidth, double screenWidth)
{
    return layoutCanvasWidth > 0 ? layoutFrame * screenWidth / layoutCanvasWidth : layoutFrame;
}

// The shadow for the page as the screen draws it: box is the page box, fitted to a page of
// pageWidth by pageHeight the way the Screen does. False when no part of the halo is on the screen,
// which is when the page reaches every edge of it.
inline bool placeShadow(const Box& box, int pageWidth, int pageHeight, int screenWidth, int screenHeight, double frame, ShadowPlace& place)
{
    Box page = fitPage(box, pageWidth, pageHeight);
    if (page.width <= 0 || page.height <= 0 || screenWidth <= 0 || screenHeight <= 0 || frame <= 0)
        return false;
    if (page.x <= 0 && page.y <= 0 && page.x + page.width >= screenWidth && page.y + page.height >= screenHeight)
        return false;
    place.width = page.width + 2 * frame;
    place.height = page.height + 2 * frame;
    place.x = page.x + page.width / 2.0;
    place.y = page.y + page.height / 2.0;
    place.left = page.x - frame;
    place.top = page.y - frame;
    return true;
}

} // namespace BiscottiWeb
