#include "FocusFrame.h"

#include "NodeFrameFocused.h"

namespace BiscottiWeb {

namespace {

namespace N = browser_ui::NodeFrameFocused;

} // namespace

FocusFrame::FocusFrame()
    : m_scene(N::kLayout)
    , m_timer(N::kLayout.animations[N::Anim_In].frames, N::kLayout.animations[N::Anim_Out].frames)
{
}

void FocusFrame::emit(std::vector<Quad>& quads, const Box& box, int viewWidth, int viewHeight, double now)
{
    auto pose = m_timer.pose(now);
    FramePlace place;
    if (!pose.drawn || !placeFrame(pose.rect, viewWidth, viewHeight, box, place))
        return;
    // The layout's sizes are the TV's, so the GamePad gets what the frame adds at its own scale.
    double scale = static_cast<double>(box.width) / viewWidth;
    m_scene.reset();
    m_scene.animate(pose.out ? N::Anim_Out : N::Anim_In, static_cast<float>(pose.frame));
    m_scene.setWidth(N::W_NodeFrame, static_cast<float>(frameSize(place.width, m_scene.width(N::W_NodeFrame), kFrameNodeWidth, scale)));
    m_scene.setHeight(N::W_NodeFrame, static_cast<float>(frameSize(place.height, m_scene.height(N::W_NodeFrame), kFrameNodeHeight, scale)));
    m_scene.emit(quads, static_cast<float>(place.x), static_cast<float>(place.y));
}

} // namespace BiscottiWeb
