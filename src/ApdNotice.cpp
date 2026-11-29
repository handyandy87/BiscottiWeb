#include "Messages.h"

#include "ApdNotice.h"

#include "APD.h"

namespace BiscottiWeb {

namespace {

namespace A = browser_ui::APD;

} // namespace

ApdNotice::ApdNotice()
    : m_scene(A::kLayout)
    , m_timer(static_cast<double>(A::kLayout.animations[A::Anim_In].frames))
{
    m_scene.setText(A::T_ConfigSaTv, stockText("APD_Message"));
}

void ApdNotice::emit(std::vector<Quad>& quads, float x, float y, double now)
{
    if (!m_timer.visible(now))
        return;
    m_scene.reset();
    if (m_timer.wanted())
        m_scene.animate(A::Anim_In, static_cast<float>(m_timer.frame(now)));
    else
        m_scene.animate(A::Anim_Out, static_cast<float>(m_timer.frame(now)));
    m_scene.emit(quads, x, y);
}

} // namespace BiscottiWeb
