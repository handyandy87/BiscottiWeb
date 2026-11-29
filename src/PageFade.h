// The page's fades from the Desk layout: In and Out on N_DeskAnimInOut, and the Next and Prev pairs
// on N_DeskAnimPrevNext, which also scale the page about its middle. Each fade drives one of the two
// panes, and the other one rests at alpha 0 in the layout, so only the driven pane's alpha counts.

#pragma once

#include "Desk.h"
#include "Scene.h"

namespace BiscottiWeb {

struct DeskPose {
    float alpha { 1 };
    float scale { 1 };
};

struct PageBox {
    int x { 0 };
    int y { 0 };
    int width { 0 };
    int height { 0 };
};

// box scaled about its middle, rounded to whole pixels.
inline PageBox scaleAbout(const PageBox& box, float scale)
{
    int width = static_cast<int>(box.width * scale + 0.5f);
    int height = static_cast<int>(box.height * scale + 0.5f);
    return { box.x + (box.width - width) / 2, box.y + (box.height - height) / 2, width, height };
}

// The page's alpha, 0 to 1, and scale at a frame of one of Desk's animations. Past the end it holds
// the last frame. The Limited bounces have no alpha track and come back at alpha 1 and scale 1,
// since stepLimited scales the page for them.
inline DeskPose deskPose(Scene& desk, int animation, float frame)
{
    namespace D = browser_ui::Desk;
    desk.reset();
    float last = static_cast<float>(D::kLayout.animations[animation].frames);
    desk.animate(animation, frame < last ? frame : last);
    DeskPose pose;
    int pane = -1;
    if (animation == D::Anim_In || animation == D::Anim_Out)
        pane = D::N_DeskAnimInOut;
    else if (animation == D::Anim_NextFadeIn || animation == D::Anim_NextFadeOut || animation == D::Anim_PrevFadeIn
        || animation == D::Anim_PrevFadeOut)
        pane = D::N_DeskAnimPrevNext;
    // The Prev and Next pairs key the scale too. The pane's resting scale isn't 1, so it's read
    // only while they drive it.
    if (pane == D::N_DeskAnimPrevNext)
        pose.scale = desk.scaleX(pane);
    if (pane >= 0)
        pose.alpha = desk.alpha(pane) / 255;
    return pose;
}

} // namespace BiscottiWeb
