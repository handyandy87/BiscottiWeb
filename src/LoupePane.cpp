#include "LoupePane.h"

#include "Loupe.h"
#include "LoupeFrame.h"
#include "LoupeRailDrc.h"
#include "LoupeRailTv.h"

#include <cmath>

namespace BiscottiWeb {

namespace {

namespace L = browser_ui::Loupe;
namespace F = browser_ui::LoupeFrame;
namespace RD = browser_ui::LoupeRailDrc;
namespace RT = browser_ui::LoupeRailTv;

// Degrees past the rest at which the hint's picture is tipped all the way.
constexpr double kFullTip = 20;

void fade(Scene& scene, const TiltFade& marks, int in, int out, double now)
{
    scene.reset();
    scene.animate(marks.wanted() ? in : out, static_cast<float>(marks.frame(now)));
}

} // namespace

LoupePane::LoupePane()
    : m_frame(F::kLayout)
    , m_railTv(RT::kLayout)
    , m_railPad(RD::kLayout)
    , m_hint(L::kLayout)
    , m_marks(static_cast<double>(F::kLayout.animations[F::Anim_In].frames))
{
}

bool LoupePane::update(bool on, double now)
{
    bool changed = m_marks.update(on, now);
    if (changed && on)
        m_since = now;
    bool hint = on && now - m_since < kHintMs;
    return m_hintFade.update(hint, now) || changed;
}

void LoupePane::emitTv(std::vector<Quad>& quads, float x, float y, double now)
{
    if (!m_marks.visible(now))
        return;
    fade(m_frame, m_marks, F::Anim_In, F::Anim_Out, now);
    if (m_marks.wanted() && !m_marks.animating(now))
        m_frame.animate(F::Anim_Wait, static_cast<float>(m_marks.waitFrame(now, F::kLayout.animations[F::Anim_Wait].frames)));
    m_frame.emit(quads, x, y);
    fade(m_railTv, m_marks, RT::Anim_In, RT::Anim_Out, now);
    m_railTv.emit(quads, x, y);
    if (!m_hintFade.visible(now))
        return;
    fade(m_hint, m_hintFade, L::Anim_In, L::Anim_Out, now);
    double tip = std::min(1.0, std::fabs(m_degrees) / kFullTip);
    m_hint.animate(m_degrees < 0 ? L::Anim_DrcUp : L::Anim_DrcDown, static_cast<float>(tip * L::kLayout.animations[L::Anim_DrcUp].frames));
    m_hint.emit(quads, x, y);
}

void LoupePane::emitGamePad(std::vector<Quad>& quads, float x, float y, double now)
{
    if (!m_marks.visible(now))
        return;
    fade(m_railPad, m_marks, RD::Anim_In, RD::Anim_Out, now);
    m_railPad.emit(quads, x, y);
}

} // namespace BiscottiWeb
