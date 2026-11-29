#include "TvTouchMark.h"

#include "TouchMark.h"

#include <cmath>

namespace BiscottiWeb {

namespace {

namespace TM = browser_ui::TouchMark;

constexpr double kFrameMs = 1000.0 / 60;

} // namespace

TvTouchMark::TvTouchMark()
    : m_scene(TM::kLayout)
{
}

void TvTouchMark::hold(double x, double y, const Box& gamePad, const Box& tv, double now)
{
    double tvX = 0;
    double tvY = 0;
    if (!touchOnTv(x, y, gamePad, tv, tvX, tvY))
        return;
    m_x = tvX;
    m_y = tvY;
    if (!m_held)
        m_since = now;
    m_held = true;
    m_liftedAt = -1;
}

void TvTouchMark::lift(double now)
{
    if (!m_held)
        return;
    m_held = false;
    m_liftedAt = now;
}

bool TvTouchMark::visible(double now) const
{
    if (m_held)
        return true;
    float emitFrames = static_cast<float>(m_scene.layout().animations[TM::Anim_Emit].frames);
    return m_liftedAt >= 0 && (now - m_liftedAt) / kFrameMs < emitFrames;
}

void TvTouchMark::emit(std::vector<Quad>& quads, double now)
{
    if (!visible(now))
        return;
    m_scene.reset();
    if (m_held) {
        float waitFrames = static_cast<float>(m_scene.layout().animations[TM::Anim_Wait].frames);
        m_scene.animate(TM::Anim_Wait, static_cast<float>(std::fmod((now - m_since) / kFrameMs, waitFrames)));
    } else
        m_scene.animate(TM::Anim_Emit, static_cast<float>((now - m_liftedAt) / kFrameMs));
    m_scene.emit(quads, static_cast<float>(m_x), static_cast<float>(m_y));
}

} // namespace BiscottiWeb
