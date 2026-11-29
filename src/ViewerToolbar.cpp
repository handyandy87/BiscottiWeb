#include "Messages.h"

#include "ViewerToolbar.h"

#include "ToolbarIv.h"

#include <algorithm>
#include <vector>

namespace BiscottiWeb {

namespace T = browser_ui::ToolbarIv;

void poseViewerToolbar(Scene& toolbar, bool top, double moveFrame, float inFrame, ViewerButton pressed, const std::function<bool(ViewerButton)>& enabled, const PressMotion* motion, double now, float outFrame)
{
    toolbar.reset();
    if (moveFrame >= 0)
        toolbar.animate(top ? T::Anim_BtoT : T::Anim_TtoB, static_cast<float>(moveFrame));
    else if (outFrame >= 0)
        toolbar.animate(top ? T::Anim_FrameOutT : T::Anim_FrameOutB, std::min<float>(outFrame, T::kLayout.animations[top ? T::Anim_FrameOutT : T::Anim_FrameOutB].frames));
    else if (top)
        toolbar.animate(T::Anim_FrameInT, -1);
    else
        toolbar.animate(T::Anim_FrameInB, std::min<float>(inFrame, T::kLayout.animations[T::Anim_FrameInB].frames));
    toolbar.setText(T::T_TextQuit, stockText("ImageViewer_Close"));
    toolbar.setText(T::T_TextCopyUrl, stockText("ImageViewer_CopyUrl"));
    struct Group {
        ViewerButton button;
        int group;
    };
    for (auto [button, group] : { Group { ViewerButton::Close, T::Group_Quit }, Group { ViewerButton::CopyUrl, T::Group_CopyUrl },
             Group { ViewerButton::ZoomOut, T::Group_Minus }, Group { ViewerButton::ZoomIn, T::Group_Plus }, Group { ViewerButton::Display, T::Group_Display } }) {
        if (!enabled(button))
            toolbar.animate(T::Anim_Invalid, -1, group);
        else if (motion) {
            using Kind = PressMotion::Kind;
            // No KeyDecideT: a button press plays KeyDecideB with the bar at either edge.
            auto animationOf = [&](Kind kind) -> int {
                switch (kind) {
                case Kind::Select:
                    return top ? T::Anim_SelectT : T::Anim_SelectB;
                case Kind::Unselect:
                    return top ? T::Anim_UnselectT : T::Anim_UnselectB;
                case Kind::Decide:
                    return top ? T::Anim_DecideT : T::Anim_DecideB;
                default:
                    return T::Anim_KeyDecideB;
                }
            };
            auto pose = motion->pose(static_cast<int>(button), now, [&](Kind kind) { return static_cast<float>(T::kLayout.animations[animationOf(kind)].frames); });
            if (pose)
                toolbar.animate(animationOf(pose->kind), pose->frame, group);
        } else if (button == pressed)
            toolbar.animate(top ? T::Anim_SelectT : T::Anim_SelectB, -1, group);
    }
    // A switch that can't be used keeps Invalid's dimmed icon.
    if (enabled(ViewerButton::Display)) {
        const std::vector<int> displayIcons { T::P_PictDisplay_00, T::P_PictDisplay_01 };
        toolbar.animate(top ? T::Anim_BtoT : T::Anim_TtoB, moveFrame >= 0 ? static_cast<float>(moveFrame) : -1, displayIcons);
    }
}

} // namespace BiscottiWeb
