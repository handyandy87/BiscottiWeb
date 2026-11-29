#include "ScrollIndicators.h"

#include "ScrollIndicatorDrc.h"
#include "ScrollIndicatorTv.h"

#include <algorithm>
#include <utility>

namespace BiscottiWeb {

namespace {

// In and Out are 10 frames in both layouts.
constexpr float kFadeFrames = 10;

// Whether a scroll asked for on an axis found the page already at that end.
bool pushingEnd(const ScrollAxis& axis, int asked)
{
    int range = axis.content - axis.visible;
    if (range <= 0 || !asked)
        return false;
    return asked < 0 ? axis.position <= 0 : axis.position >= range;
}

float animationFrames(const Scene& scene, int animation)
{
    return static_cast<float>(scene.layout().animations[animation].frames);
}

} // namespace

ScrollIndicators::ScreenScenes::ScreenScenes(const browser_ui::Layout& layout, int pane, int animIn, int animOut, int animLimit, int animRelease)
    : vertical(layout)
    , horizontal(layout)
    , pane(pane)
    , animIn(animIn)
    , animOut(animOut)
    , animLimit(animLimit)
    , animRelease(animRelease)
    , thickness(vertical.height(pane))
    , minimum(vertical.width(pane))
{
}

ScrollIndicators::ScrollIndicators()
    : m_gamePad(browser_ui::ScrollIndicatorDrc::kLayout, browser_ui::ScrollIndicatorDrc::W_ScrollIndicatorDrc,
          browser_ui::ScrollIndicatorDrc::Anim_In, browser_ui::ScrollIndicatorDrc::Anim_Out, browser_ui::ScrollIndicatorDrc::Anim_Limit,
          browser_ui::ScrollIndicatorDrc::Anim_Release)
    , m_tv(browser_ui::ScrollIndicatorTv::kLayout, browser_ui::ScrollIndicatorTv::W_ScrollIndicatorTv, browser_ui::ScrollIndicatorTv::Anim_In,
          browser_ui::ScrollIndicatorTv::Anim_Out, browser_ui::ScrollIndicatorTv::Anim_Limit, browser_ui::ScrollIndicatorTv::Anim_Release)
    , m_fade(kFadeFrames, kFadeFrames, kHold)
{
}

void ScrollIndicators::restart()
{
    m_have = false;
}

void ScrollIndicators::wake(double now)
{
    m_fade.wake(now);
}

bool ScrollIndicators::update(const ScrollAxis& x, const ScrollAxis& y, int askedX, int askedY, double now)
{
    bool wasVisible = m_fade.visible();
    bool wasMoving = m_fade.moving();
    bool moved = m_have && (x.position != m_x.position || y.position != m_y.position);
    bool resized = x.visible != m_x.visible || x.content != m_x.content || y.visible != m_y.visible || y.content != m_y.content;
    m_x = x;
    m_y = y;
    m_have = true;

    // A bar turns orange while a scroll pushes against its end, and back once it stops.
    bool edgeMoved = false;
    for (auto [edge, pushing] : { std::pair { &m_edgeX, pushingEnd(x, askedX) }, std::pair { &m_edgeY, pushingEnd(y, askedY) } }) {
        if (pushing != edge->pushing) {
            edge->pushing = pushing;
            edge->since = now;
        }
        float frames = edge->since < 0 ? 0 : static_cast<float>((now - edge->since) * IndicatorFade::kFramesPerMs);
        // Limit and Release are both 10 frames, and one more draw puts each at its end.
        if (edge->since >= 0 && frames < kFadeFrames + 1)
            edgeMoved = true;
    }
    if (moved || m_edgeX.pushing || m_edgeY.pushing)
        m_fade.wake(now);
    m_fade.step(now);
    m_now = now;
    if (!m_fade.visible())
        m_edgeX.since = m_edgeY.since = -1;
    return m_fade.visible() != wasVisible || m_fade.moving() || wasMoving || (m_fade.visible() && (moved || resized || edgeMoved));
}

void ScrollIndicators::pose(const ScreenScenes& screen, Scene& scene, const Edge& edge)
{
    scene.reset();
    switch (m_fade.phase()) {
    case IndicatorFade::Phase::In:
        scene.animate(screen.animIn, std::min(m_fade.frame(m_now), animationFrames(scene, screen.animIn)));
        break;
    case IndicatorFade::Phase::Out:
        scene.animate(screen.animOut, std::min(m_fade.frame(m_now), animationFrames(scene, screen.animOut)));
        break;
    case IndicatorFade::Phase::Shown:
    case IndicatorFade::Phase::Hidden:
        break;
    }
    if (edge.since < 0)
        return;
    float frame = static_cast<float>((m_now - edge.since) * IndicatorFade::kFramesPerMs);
    int animation = edge.pushing ? screen.animLimit : screen.animRelease;
    if (edge.pushing || frame < animationFrames(scene, animation))
        scene.animate(animation, std::min(frame, animationFrames(scene, animation)));
}

void ScrollIndicators::emit(bool tv, const Box& page, std::vector<Quad>& quads)
{
    if (!m_fade.visible())
        return;
    auto& screen = tv ? m_tv : m_gamePad;
    bool vertical = m_y.visible > 0 && m_y.content > m_y.visible;
    bool across = m_x.visible > 0 && m_x.content > m_x.visible;
    for (bool isVertical : { true, false }) {
        auto place = placeIndicator(page, isVertical ? m_y : m_x, isVertical, isVertical ? across : vertical, screen.thickness, screen.minimum);
        if (!place.shown)
            continue;
        Scene& scene = isVertical ? screen.vertical : screen.horizontal;
        pose(screen, scene, isVertical ? m_edgeY : m_edgeX);
        // The window's art is a bar lying down, so the vertical one is the same bar turned on its
        // side.
        scene.setWidth(screen.pane, isVertical ? place.height : place.width);
        scene.setHeight(screen.pane, isVertical ? place.width : place.height);
        if (isVertical)
            scene.setRotation(screen.pane, 90);
        scene.emit(quads, place.centerX, place.centerY);
    }
}

} // namespace BiscottiWeb
