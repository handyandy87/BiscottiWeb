#include "SelectFrame.h"

#include "SelectFrameDrc.h"

#include <cmath>

namespace BiscottiWeb {

namespace {

namespace S = browser_ui::SelectFrameDrc;

} // namespace

SelectFrame::SelectFrame()
    : m_scene(S::kLayout)
    , m_timer(S::kLayout.animations[S::Anim_In].frames, S::kLayout.animations[S::Anim_Out].frames)
{
}

void SelectFrame::emit(std::vector<Quad>& quads, const Box& box, int viewWidth, int viewHeight, double now)
{
    auto pose = m_timer.pose(now);
    FramePlace place;
    if (!pose.drawn || !placeFrame(pose.rect, viewWidth, viewHeight, box, place))
        return;
    double scale = static_cast<double>(box.width) / viewWidth;
    m_scene.reset();
    switch (pose.phase) {
    case PointedPhase::In:
        m_scene.animate(S::Anim_In, static_cast<float>(pose.frame));
        break;
    case PointedPhase::Hold:
        m_scene.animate(S::Anim_Wait, static_cast<float>(std::fmod(pose.frame, S::kLayout.animations[S::Anim_Wait].frames)));
        break;
    case PointedPhase::Out:
        m_scene.animate(S::Anim_Out, static_cast<float>(pose.frame));
        break;
    }
    for (int window : { S::W_SelectFrame_00, S::W_SelectFrame_01 }) {
        m_scene.setWidth(window, static_cast<float>(selectFrameSize(place.width, scale)));
        m_scene.setHeight(window, static_cast<float>(selectFrameSize(place.height, scale)));
    }
    m_scene.emit(quads, static_cast<float>(place.x), static_cast<float>(place.y));
}

} // namespace BiscottiWeb
