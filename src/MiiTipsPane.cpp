#include "Messages.h"

#include "MiiTipsPane.h"

#include "MiiTipsDrc.h"

#include <algorithm>
#include <cmath>

namespace BiscottiWeb {

namespace {

namespace M = browser_ui::MiiTipsDrc;

constexpr int kLinePoses[] = { M::Anim__1Line, M::Anim__2Line, M::Anim__3Line, M::Anim__4Line };

} // namespace

MiiTipsPane::MiiTipsPane()
    : m_scene(M::kLayout)
    , m_timer(static_cast<double>(M::kLayout.animations[M::Anim_In].frames), static_cast<double>(M::kLayout.animations[M::Anim_Out].frames), kHoldMs)
{
}

void MiiTipsPane::show(const MiiTip& tip, double now)
{
    const std::string text = stockText(tip.label);
    m_lines = std::clamp(tipLines(text.c_str()), 1, 4);
    m_scene.setText(M::T_Contents, text);
    m_timer.show(now);
}

bool MiiTipsPane::tap(int x, int y, double now)
{
    if (!m_timer.visible(now))
        return false;
    if (!m_scene.paneRect(M::B_Balloon, m_x, m_y).contains(x, y))
        return false;
    return m_timer.dismiss(now);
}

bool MiiTipsPane::fading(double now) const
{
    auto phase = m_timer.phase(now);
    return phase == TipBalloonTimer::Phase::In || phase == TipBalloonTimer::Phase::Out;
}

void MiiTipsPane::emit(std::vector<Quad>& quads, float x, float y, double now)
{
    m_x = x;
    m_y = y;
    auto phase = m_timer.phase(now);
    if (phase == TipBalloonTimer::Phase::Hidden)
        return;
    m_scene.reset();
    float frame = static_cast<float>(m_timer.frame(now));
    // Wait and Out start from where In left the balloon.
    float inEnd = static_cast<float>(M::kLayout.animations[M::Anim_In].frames);
    m_scene.animate(M::Anim_In, phase == TipBalloonTimer::Phase::In ? frame : inEnd);
    if (phase == TipBalloonTimer::Phase::Out)
        m_scene.animate(M::Anim_Out, frame);
    else if (phase == TipBalloonTimer::Phase::Wait)
        m_scene.animate(M::Anim_Wait, std::fmod(frame, static_cast<float>(M::kLayout.animations[M::Anim_Wait].frames)));
    // The line pose goes last: Wait keys the text's height and place for four lines.
    m_scene.animate(kLinePoses[m_lines - 1], 0);
    m_scene.emit(quads, x, y);
}

} // namespace BiscottiWeb
