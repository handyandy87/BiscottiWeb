#include "HomeNixPane.h"

#include "HomeNixSign.h"

namespace BiscottiWeb {

namespace {

namespace H = browser_ui::HomeNixSign;

} // namespace

HomeNixPane::HomeNixPane()
    : m_scene(H::kLayout)
    , m_timer(static_cast<double>(H::kLayout.animations[H::Anim_HomeNixSign].frames))
{
}

void HomeNixPane::emit(std::vector<Quad>& quads, float x, float y, double now)
{
    if (!m_timer.visible(now))
        return;
    m_scene.reset();
    m_scene.animate(H::Anim_HomeNixSign, static_cast<float>(m_timer.frame(now)));
    m_scene.emit(quads, x, y);
}

} // namespace BiscottiWeb
