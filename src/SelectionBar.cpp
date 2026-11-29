#include "SelectionBar.h"

#include "MainDrc.h"
#include "ToolbarRs.h"

#include <algorithm>
#include <cmath>

namespace BiscottiWeb {

namespace {

namespace R = browser_ui::ToolbarRs;

constexpr double kFramesPerMs = 60 / 1000.0;

std::vector<int> buttonPanes(SelectionBar::Button button)
{
    if (button == SelectionBar::Button::Copy)
        return { R::W_BtnCopy, R::P_ShadowCopy, R::T_Copy };
    return { R::W_BtnWS, R::P_ShadowWS, R::T_WS };
}

} // namespace

SelectionBar::SelectionBar()
    : m_scene(R::kLayout)
    , m_rest(R::kLayout)
{
    // Where MainDrc puts the toolbar, which this one stands in for.
    Scene main(browser_ui::MainDrc::kLayout);
    m_at = main.origin(browser_ui::MainDrc::L_Toolbar, main.layout().width / 2, main.layout().height / 2);
    m_rest.animate(R::Anim_FrameIn);
}

void SelectionBar::show(double now)
{
    m_up = true;
    m_pressed = m_chose = m_used = Button::None;
    m_press.clear();
    m_start = now;
}

void SelectionBar::hide(Button chose, double now)
{
    if (!m_up)
        return;
    m_up = false;
    m_chose = chose;
    m_used = chose;
    m_pressed = Button::None;
    m_start = now;
}

float SelectionBar::frames() const
{
    return static_cast<float>(R::kLayout.animations[m_up ? R::Anim_FrameIn : R::Anim_FrameOut].frames);
}

float SelectionBar::frame(double now) const
{
    return static_cast<float>(std::max(0.0, now - m_start) * kFramesPerMs);
}

bool SelectionBar::showing(double now) const
{
    return m_up || frame(now) < frames();
}

bool SelectionBar::moving(double now) const
{
    // Wait's sheen runs on while it's up.
    return m_up || frame(now) < frames();
}

SelectionBar::Button SelectionBar::hit(int x, int y) const
{
    if (!m_up)
        return Button::None;
    if (m_rest.paneRect(R::B_BtnCopy, m_at).contains(x, y))
        return Button::Copy;
    if (m_rest.paneRect(R::B_BtnWS, m_at).contains(x, y))
        return Button::Search;
    return Button::None;
}

void SelectionBar::emit(std::vector<Quad>& quads, double now)
{
    if (!showing(now))
        return;
    float at = std::min(frame(now), frames());
    m_scene.reset();
    m_scene.setText(R::T_Copy, m_copyLabel);
    m_scene.setText(R::T_WS, m_searchLabel);
    m_scene.animate(m_up ? R::Anim_FrameIn : R::Anim_FrameOut, at);
    if (m_up) {
        float sheen = static_cast<float>(R::kLayout.animations[R::Anim_Wait].frames);
        m_scene.animate(R::Anim_Wait, std::fmod(frame(now), sheen));
    }
    if (!m_motion) {
        if (m_pressed != Button::None)
            m_scene.animate(R::Anim_Select, -1, buttonPanes(m_pressed));
        if (!m_up && m_chose != Button::None)
            m_scene.animate(R::Anim_Decide, std::min<float>(frame(now), R::kLayout.animations[R::Anim_Decide].frames), buttonPanes(m_chose));
    } else {
        // A button held plays Select, then Decide if it was used or Unselect if the finger slid off.
        m_press.update(m_pressed == Button::None ? -1 : static_cast<int>(m_pressed), m_used == Button::None ? -1 : static_cast<int>(m_used), now);
        m_used = Button::None;
        using Kind = PressMotion::Kind;
        auto animationOf = [](Kind kind) { return kind == Kind::Select ? R::Anim_Select : kind == Kind::Unselect ? R::Anim_Unselect : R::Anim_Decide; };
        for (Button button : { Button::Copy, Button::Search }) {
            auto pose = m_press.pose(static_cast<int>(button), now, [&](Kind kind) { return static_cast<float>(R::kLayout.animations[animationOf(kind)].frames); });
            if (pose)
                m_scene.animate(animationOf(pose->kind), pose->frame, buttonPanes(button));
        }
    }
    m_scene.emit(quads, m_at.x, m_at.y);
}

} // namespace BiscottiWeb
