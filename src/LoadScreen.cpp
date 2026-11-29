#include "LoadScreen.h"

#include "AppLoading.h"
#include "DummyProgBarTv.h"
#include "LoadingIcon.h"

namespace BiscottiWeb {

namespace {

namespace A = browser_ui::AppLoading;
namespace I = browser_ui::LoadingIcon;

} // namespace

LoadScreen::LoadScreen(bool japanese)
    : m_scene(A::kLayout)
    , m_bar(browser_ui::DummyProgBarTv::kLayout)
    , m_timer(static_cast<double>(A::kLayout.animations[A::Anim_Out].frames))
    , m_japanese(japanese)
{
}

void LoadScreen::emit(std::vector<Quad>& quads, float x, float y, double now)
{
    auto phase = m_timer.phase(now);
    if (phase != LoadScreenTimer::Phase::Showing && phase != LoadScreenTimer::Phase::Leaving)
        return;
    m_scene.reset();
    // RegionSwitch's frame 1 swaps the logo to the English one, and frame 0 keeps the Japanese.
    if (!m_japanese)
        m_scene.animate(A::Anim_RegionSwitch, 1);
    // The window and its text are for the messages the first start shows, which Biscotti Web has none of.
    m_scene.setVisible(A::W_Wait, false);
    m_scene.setVisible(A::T_Wait, false);
    if (Scene* spinner = m_scene.part(A::L_Loading))
        spinner->animate(I::Anim_Default, static_cast<float>(m_timer.spinFrame(now, spinner->layout().animations[I::Anim_Default].frames)));
    if (phase == LoadScreenTimer::Phase::Leaving)
        m_scene.animate(A::Anim_Out, static_cast<float>(m_timer.outFrame(now)));
    m_scene.emit(quads, x, y);
    if (LoadScreenTimer::barShown(phase)) {
        m_bar.reset();
        m_bar.emit(quads, x, y);
    }
}

} // namespace BiscottiWeb
