#include "Messages.h"

#include "TvCurtain.h"

#include "Curtain.h"
#include "CurtainReminder.h"
#include "Effect.h"
#include "SpotLight.h"

#include <algorithm>
#include <cmath>

namespace BiscottiWeb {

namespace {

constexpr double kFramesPerMs = 60 / 1000.0;
// The valance goes up this much faster than it came down.
constexpr float kTopOutRate = 1.8f;

namespace C = browser_ui::Curtain;
namespace R = browser_ui::CurtainReminder;
namespace L = browser_ui::SpotLight;
namespace E = browser_ui::Effect;

float framesOf(const Scene& scene, int animation)
{
    return static_cast<float>(scene.layout().animations[animation].frames);
}

} // namespace

TvCurtain::TvCurtain()
    : m_drapes(C::kLayout)
    , m_reminder(R::kLayout)
    , m_lights(L::kLayout)
    , m_stars(E::kLayout)
{
    m_drapes.setText(C::T_Info_02, stockText("Curtain_Open_Gorgeous_Back"));
}

void TvCurtain::set(bool closed, double now, bool atRest)
{
    if (closed == m_closed)
        return;
    m_quiet = false;
    if (closed && atRest) {
        // The slide, the valance's drop and the drapes' turn are over before the first frame.
        m_moveFrom = framesOf(m_drapes, C::Anim_Move_In);
        m_topFrom = framesOf(m_drapes, C::Anim_TopCurtain_In);
        m_since = now - (framesOf(m_drapes, C::Anim_Turn_ToIn) + framesOf(m_drapes, C::Anim_Turn_InToWait)) / kFramesPerMs;
        m_closed = true;
        m_showing = true;
        m_quiet = true;
        return;
    }
    float t = m_showing ? static_cast<float>((now - m_since) * kFramesPerMs) : 1e9f;
    float move = framesOf(m_drapes, C::Anim_Move_In);
    if (m_closed) {
        m_moveFrom = std::min(m_moveFrom + t, move);
        m_topFrom = std::min(m_topFrom + t, framesOf(m_drapes, C::Anim_TopCurtain_In));
    } else {
        m_moveFrom = std::max(m_moveFrom - t, 0.0f);
        m_topFrom = std::max(m_topFrom - t * kTopOutRate, 0.0f);
    }
    m_closed = closed;
    m_since = now;
    m_showing = true;
}

void TvCurtain::pose(double now)
{
    if (!m_showing)
        return;
    float t = static_cast<float>((now - m_since) * kFramesPerMs);
    m_drapes.reset();
    m_reminder.reset();
    float move = framesOf(m_drapes, C::Anim_Move_In);
    float topIn = framesOf(m_drapes, C::Anim_TopCurtain_In);
    float turnIn = framesOf(m_drapes, C::Anim_Turn_ToIn);
    float turnSettle = framesOf(m_drapes, C::Anim_Turn_InToWait);
    if (m_closed) {
        // The drapes slide in, the valance drops and settles, and the drapes sway from then on.
        m_drapes.animate(C::Anim_Move_In, std::min(m_moveFrom + t, move));
        float top = m_topFrom + t;
        if (top < topIn)
            m_drapes.animate(C::Anim_TopCurtain_In, top);
        else
            m_drapes.animate(C::Anim_TopCurtain_InToWait, std::min(top - topIn, framesOf(m_drapes, C::Anim_TopCurtain_InToWait)));
        if (t < turnIn)
            m_drapes.animate(C::Anim_Turn_ToIn, t);
        else if (t < turnIn + turnSettle)
            m_drapes.animate(C::Anim_Turn_InToWait, t - turnIn);
        else
            m_drapes.animate(C::Anim_Turn_Wait, std::fmod(t - turnIn - turnSettle, framesOf(m_drapes, C::Anim_Turn_Wait)));
        if (t >= move - m_moveFrom)
            m_drapes.animate(C::Anim_Info_In, std::min(t - (move - m_moveFrom), framesOf(m_drapes, C::Anim_Info_In)));
        m_reminder.animate(R::Anim_In, std::min(t, framesOf(m_reminder, R::Anim_In)));
        m_reminder.animate(R::Anim_Close, std::min(t, framesOf(m_reminder, R::Anim_Close)));
        m_reminder.animate(R::Anim_Wait, std::fmod(t, framesOf(m_reminder, R::Anim_Wait)));
        return;
    }
    // Opening runs the slide and the valance backward, and the drapes stop swaying.
    float out = framesOf(m_drapes, C::Anim_Turn_ToOut);
    if (t >= std::max({ m_moveFrom, m_topFrom / kTopOutRate, out, framesOf(m_drapes, C::Anim_Info_Out), framesOf(m_reminder, R::Anim_Out) })) {
        m_showing = false;
        return;
    }
    m_drapes.animate(C::Anim_Move_In, std::max(m_moveFrom - t, 0.0f));
    m_drapes.animate(C::Anim_TopCurtain_In, std::max(m_topFrom - t * kTopOutRate, 0.0f));
    m_drapes.animate(C::Anim_Turn_ToOut, std::min(t, out));
    m_drapes.animate(C::Anim_Info_Out, std::min(t, framesOf(m_drapes, C::Anim_Info_Out)));
    m_reminder.animate(R::Anim_Open, std::min(t, framesOf(m_reminder, R::Anim_Open)));
    m_reminder.animate(R::Anim_Out, std::min(t, framesOf(m_reminder, R::Anim_Out)));
}

void TvCurtain::poseShow(double frame, double release)
{
    auto pose = m_model.pose(frame, release);
    m_show = pose.active;
    if (!pose.active)
        return;
    m_lights.reset();
    m_lights.animate(L::Anim_Transparency_In, static_cast<float>(pose.fade));
    static constexpr int kMoves[] = { L::Anim_Move_StartToWait, L::Anim_Move_Wait, L::Anim_Move_WaitToCenter, L::Anim_Move_CenterToWait };
    m_lights.animate(kMoves[static_cast<int>(pose.move)], static_cast<float>(pose.moveFrame));
    m_throwing = pose.stars >= 0;
    if (m_throwing) {
        m_stars.reset();
        m_stars.animate(E::Anim_Effect, static_cast<float>(pose.stars));
    }
}

void TvCurtain::emitShow(std::vector<Quad>& quads, float x, float y)
{
    if (!m_show)
        return;
    m_lights.emit(quads, x, y);
    if (m_throwing)
        m_stars.emit(quads, x, y);
}

void TvCurtain::emitTv(std::vector<Quad>& quads, float x, float y)
{
    if (m_showing)
        m_drapes.emit(quads, x, y);
}

void TvCurtain::emitGamePad(std::vector<Quad>& quads)
{
    // The layout puts the balloon at the GamePad's top right itself.
    if (m_showing && !m_quiet)
        m_reminder.emit(quads, 854 / 2.0f, 480 / 2.0f);
}

} // namespace BiscottiWeb
