#include "TouchRipple.h"

#include "TouchEffectMDrc.h"
#include "TouchEffectMTv.h"
#include "TouchEffectSDrc.h"
#include "TouchEffectSTv.h"

namespace BiscottiWeb {

namespace {

constexpr int kEmitM = browser_ui::TouchEffectMDrc::Anim_Emit;
static_assert(static_cast<int>(browser_ui::TouchEffectMDrc::Anim_Emit) == static_cast<int>(browser_ui::TouchEffectMTv::Anim_Emit));
constexpr int kEmitS = browser_ui::TouchEffectSDrc::Anim_Emit;
static_assert(static_cast<int>(browser_ui::TouchEffectSDrc::Anim_Emit) == static_cast<int>(browser_ui::TouchEffectSTv::Anim_Emit));

const browser_ui::Layout& padLayout(TouchRipple::Size size)
{
    return size == TouchRipple::Size::Page ? browser_ui::TouchEffectMDrc::kLayout : browser_ui::TouchEffectSDrc::kLayout;
}

} // namespace

TouchRipple::TouchRipple(Size size)
    : m_pad(padLayout(size))
    , m_tv(size == Size::Page ? browser_ui::TouchEffectMTv::kLayout : browser_ui::TouchEffectSTv::kLayout)
    , m_timer(static_cast<double>(padLayout(size).animations[size == Size::Page ? kEmitM : kEmitS].frames))
    , m_emit(size == Size::Page ? kEmitM : kEmitS)
{
}

void TouchRipple::tap(double x, double y, const Box& gamePad, const Box& tv, double now)
{
    Ripple ripple;
    ripple.padX = x;
    ripple.padY = y;
    ripple.start = now;
    ripple.onTv = touchOnTv(x, y, gamePad, tv, ripple.tvX, ripple.tvY);
    m_timer.tap(ripple);
}

void TouchRipple::emit(bool tv, std::vector<Quad>& quads, double now)
{
    Scene& scene = tv ? m_tv : m_pad;
    for (auto& ripple : m_timer.live()) {
        double frame = RippleTimer::frameAt(ripple, now);
        if (frame < 0 || frame >= scene.layout().animations[m_emit].frames || (tv && !ripple.onTv))
            continue;
        scene.reset();
        scene.animate(m_emit, static_cast<float>(frame));
        scene.emit(quads, static_cast<float>(tv ? ripple.tvX : ripple.padX), static_cast<float>(tv ? ripple.tvY : ripple.padY));
    }
}

} // namespace BiscottiWeb
