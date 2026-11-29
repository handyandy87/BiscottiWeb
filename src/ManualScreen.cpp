#include "ManualScreen.h"
#include "OwnText.h"

#include "Curtain_2.h"
#include "Messages.h"
#include "Toc.h"
#include "TocCloseButton.h"
#include "TocItem.h"
#include "ToolbarMnl.h"

#include <algorithm>

namespace BiscottiWeb {

namespace {

namespace M = browser_ui::ToolbarMnl;
namespace C = browser_ui::Toc;
namespace I = browser_ui::TocItem;
namespace X = browser_ui::TocCloseButton;
namespace G = browser_ui::Curtain_2;

constexpr double kFramesPerMs = 60.0 / 1000;
constexpr float kRootX = 427;
constexpr float kRootY = 240;
// One row of the contents to the next, the height of TocItem's highlight.
constexpr float kRowPitch = 42;

float framesOf(const browser_ui::Layout& layout, int animation)
{
    return static_cast<float>(layout.animations[animation].frames);
}

// A pane and every pane under it, for an animation that covers all three buttons.
std::vector<int> subtree(const browser_ui::Layout& layout, int top)
{
    std::vector<int> panes;
    for (int pane = 0; pane < layout.paneCount; ++pane) {
        for (int at = pane; at >= 0; at = layout.panes[at].parent) {
            if (at == top) {
                panes.push_back(pane);
                break;
            }
        }
    }
    return panes;
}

} // namespace

ManualScreen::ManualScreen()
    : m_toolbar(M::kLayout)
    , m_tocScene(C::kLayout)
    , m_close(X::kLayout)
    , m_curtain(G::kLayout)
{
}

ManualScreen::~ManualScreen() = default;

float ManualScreen::framesSince(double at, double now) const
{
    return static_cast<float>(std::max(0.0, now - at) * kFramesPerMs);
}

void ManualScreen::setHeadings(std::vector<ManualHeading> headings)
{
    m_headings = std::move(headings);
    m_list.setCount(static_cast<int>(m_headings.size()));
    m_items.clear();
    for (auto& heading : m_headings) {
        m_items.push_back(std::make_unique<Scene>(I::kLayout));
        m_items.back()->setText(I::T_Btn_00, heading.text);
    }
}

void ManualScreen::enter(double now)
{
    if (m_active)
        return;
    m_active = true;
    m_activeAt = now;
    m_depth = 0;
    m_depthAt = -1e9;
    m_tocOpen = false;
    m_tocAt = -1e9;
    m_press.clear();
    m_pressed = ManualButton::None;
    setGuide(true, now);
}

void ManualScreen::leave(double now)
{
    if (!m_active)
        return;
    m_active = false;
    m_activeAt = now;
    if (m_tocOpen)
        closeToc(now);
    setGuide(false, now);
}

void ManualScreen::setHidden(bool hidden, double now)
{
    if (hidden == m_hidden)
        return;
    m_hidden = hidden;
    m_hiddenAt = now;
}

void ManualScreen::setDepth(int depth, double now)
{
    if ((depth > 0) != (m_depth > 0))
        m_depthAt = now;
    m_depth = std::max(0, depth);
}

ManualButton ManualScreen::hit(int x, int y) const
{
    if (!m_active || m_hidden)
        return ManualButton::None;
    if (m_toolbar.paneRect(M::B_BtnMenu, kRootX, kRootY).contains(x, y))
        return ManualButton::Contents;
    if (m_depth > 0) {
        if (m_toolbar.paneRect(M::B_BtnBack, kRootX, kRootY).contains(x, y))
            return ManualButton::Back;
        if (m_toolbar.paneRect(M::B_BtnQuit_01, kRootX, kRootY).contains(x, y))
            return ManualButton::Close;
    } else if (m_toolbar.paneRect(M::B_BtnQuit, kRootX, kRootY).contains(x, y))
        return ManualButton::Close;
    return ManualButton::None;
}

void ManualScreen::setPressed(ManualButton button, double now)
{
    m_pressed = button;
    m_press.update(button == ManualButton::None ? -1 : static_cast<int>(button), -1, now);
}

void ManualScreen::decided(ManualButton button, double now)
{
    m_pressed = ManualButton::None;
    m_press.update(-1, static_cast<int>(button), now);
}

void ManualScreen::keyed(ManualButton button, double now)
{
    m_press.key(static_cast<int>(button), false, now);
}

void ManualScreen::openToc(double now)
{
    if (m_tocOpen)
        return;
    m_tocOpen = true;
    m_tocAt = now;
    m_list.reset();
    m_tocDecided = -1;
}

void ManualScreen::closeToc(double now)
{
    if (!m_tocOpen)
        return;
    m_tocOpen = false;
    m_tocAt = now;
}

void ManualScreen::tocDecided(int row, double now)
{
    m_tocDecided = row;
    m_tocDecidedAt = now;
}

void ManualScreen::tocLimit(double now)
{
    if (framesSince(m_limitAt, now) >= framesOf(C::kLayout, C::Anim_IndicatorLimit) + framesOf(C::kLayout, C::Anim_IndicatorRelease))
        m_limitAt = now;
}

void ManualScreen::setGuide(bool on, double now)
{
    if (on == m_guide)
        return;
    m_guide = on;
    m_guideAt = now;
}

int ManualScreen::tocHit(int x, int y) const
{
    if (!m_tocOpen)
        return kTocNone;
    PanePoint closeAt = m_tocScene.origin(C::N_BtnClose, kRootX, kRootY);
    if (m_close.paneRect(X::B_BtnClose, closeAt.x, closeAt.y).contains(x, y))
        return kTocClose;
    if (!m_tocScene.paneRect(C::B_Overlay, kRootX, kRootY).contains(x, y))
        return kTocOutside;
    PanePoint base = m_tocScene.origin(C::N_ItemHBase, kRootX, kRootY);
    PanePoint top = m_tocScene.origin(C::N_ItemTop, kRootX, kRootY);
    for (int row = 0; row < TocList::kRows && m_list.top() + row < m_list.count(); ++row) {
        const Scene& item = *m_items[m_list.top() + row];
        if (item.paneRect(I::B_Btn_00, base.x, top.y + row * kRowPitch).contains(x, y))
            return m_list.top() + row;
    }
    return kTocNone;
}

bool ManualScreen::inTocScroll(int x, int y) const
{
    return m_tocOpen && m_tocScene.paneRect(C::B_ScrollArea, kRootX, kRootY).contains(x, y);
}

void ManualScreen::poseToolbar(double now)
{
    m_toolbar.reset();
    m_toolbar.setText(M::T_BtnMenu, stockText("Epub_Toolbar_TocBtn"));
    m_toolbar.setText(M::T_BtnQuit_00, stockText("Epub_Toolbar_QuitBtn"));
    m_toolbar.setText(M::T_BtnQuit_01, stockText("Epub_Toolbar_QuitBtn"));
    m_toolbar.setText(M::T_BtnBack, stockText("Epub_Toolbar_BackBtn"));
    bool shown = m_active && !m_hidden;
    double since = std::max(m_activeAt, m_hiddenAt);
    int slide = shown ? M::Anim_FrameIn : M::Anim_FrameOut;
    m_toolbar.animate(slide, std::min(framesSince(since, now), framesOf(M::kLayout, slide)));
    // FrameInTo2 brings Back in beside Close, and runs backwards to take it away.
    float to2 = std::min(framesSince(m_depthAt, now), framesOf(M::kLayout, M::Anim_FrameInTo2));
    m_toolbar.animate(M::Anim_FrameInTo2, m_depth > 0 ? to2 : framesOf(M::kLayout, M::Anim_FrameInTo2) - to2);

    static const std::vector<int> contents = subtree(M::kLayout, M::N_BtnMenu);
    static const std::vector<int> close = subtree(M::kLayout, M::N_BtnQuit);
    static const std::vector<int> back = subtree(M::kLayout, M::N_BtnBack);
    using Kind = PressMotion::Kind;
    auto animationOf = [](Kind kind) -> int {
        switch (kind) {
        case Kind::Select:
            return M::Anim_Select;
        case Kind::Unselect:
            return M::Anim_Unselect;
        case Kind::Decide:
            return M::Anim_Decide;
        default:
            return M::Anim_KeyDecide;
        }
    };
    struct Button {
        ManualButton button;
        const std::vector<int>& panes;
    };
    for (auto [button, panes] : { Button { ManualButton::Contents, contents }, Button { ManualButton::Close, close }, Button { ManualButton::Back, back } }) {
        auto pose = m_press.pose(static_cast<int>(button), now, [&](Kind kind) { return framesOf(M::kLayout, animationOf(kind)); });
        if (pose)
            m_toolbar.animate(animationOf(pose->kind), pose->frame, panes);
    }
}

void ManualScreen::poseToc(double now)
{
    m_tocScene.reset();
    m_tocScene.setText(C::T_OverlayTitle, stockText("Epub_Toc_Title"));
    int way = m_tocOpen ? C::Anim_In : C::Anim_Out;
    m_tocScene.animate(way, std::min(framesSince(m_tocAt, now), framesOf(C::kLayout, way)));
    // The thumb is as long as the part of the list that shows and sits where it does, along the
    // indicator's 90 degree turn. With everything in view, there's no indicator.
    if (m_list.count() > TocList::kRows) {
        float limit = framesSince(m_limitAt, now);
        float limitFrames = framesOf(C::kLayout, C::Anim_IndicatorLimit);
        if (limit < limitFrames)
            m_tocScene.animate(C::Anim_IndicatorLimit, limit);
        else if (limit < limitFrames + framesOf(C::kLayout, C::Anim_IndicatorRelease))
            m_tocScene.animate(C::Anim_IndicatorRelease, limit - limitFrames);
        float track = m_tocScene.width(C::W_ScrollIndicator);
        float length = track * m_list.thumbLength();
        float middle = (m_list.thumbStart() + m_list.thumbLength() / 2 - 0.5f) * track;
        m_tocScene.setWidth(C::W_ScrollIndicator, length);
        m_tocScene.setY(C::W_ScrollIndicator, m_tocScene.y(C::W_ScrollIndicator) + middle);
    } else
        m_tocScene.setVisible(C::W_ScrollIndicator, false);

    m_close.reset();
    int closeWay = m_tocOpen ? X::Anim_FrameIn : X::Anim_FrameOut;
    m_close.animate(closeWay, std::min(framesSince(m_tocAt, now), framesOf(X::kLayout, closeWay)));

    // Only the rows that show are posed.
    for (int row = m_list.top(); row < m_list.top() + TocList::kRows && row < m_list.count(); ++row) {
        Scene& item = *m_items[row];
        item.reset();
        float decided = framesSince(m_tocDecidedAt, now);
        if (row == m_tocDecided && decided < framesOf(I::kLayout, I::Anim_Decide))
            item.animate(I::Anim_Decide, decided);
        else if (row == m_list.cursor() && m_tocOpen)
            item.animate(I::Anim_Select, -1);
    }
}

void ManualScreen::emitGamePad(std::vector<Quad>& quads, double now)
{
    bool toolbarGone = !m_active && framesSince(m_activeAt, now) >= framesOf(M::kLayout, M::Anim_FrameOut);
    bool tocGone = !m_tocOpen && framesSince(m_tocAt, now) >= framesOf(C::kLayout, C::Anim_Out);
    if (!toolbarGone) {
        poseToolbar(now);
        m_toolbar.emit(quads, kRootX, kRootY);
    }
    if (tocGone)
        return;
    poseToc(now);
    m_tocScene.emit(quads, kRootX, kRootY);
    PanePoint base = m_tocScene.origin(C::N_ItemHBase, kRootX, kRootY);
    PanePoint top = m_tocScene.origin(C::N_ItemTop, kRootX, kRootY);
    for (int row = 0; row < TocList::kRows && m_list.top() + row < m_list.count(); ++row)
        m_items[m_list.top() + row]->emit(quads, base.x, top.y + row * kRowPitch);
    PanePoint closeAt = m_tocScene.origin(C::N_BtnClose, kRootX, kRootY);
    m_close.emit(quads, closeAt.x, closeAt.y);
}

void ManualScreen::emitTv(std::vector<Quad>& quads, float x, float y, double now)
{
    int way = m_guide ? G::Anim_Info_In : G::Anim_Info_Out;
    float frame = framesSince(m_guideAt, now);
    if (!m_guide && frame >= framesOf(G::kLayout, way))
        return;
    m_curtain.reset();
    m_curtain.animate(way, std::min(frame, framesOf(G::kLayout, way)));
    m_curtain.setText(G::T_Info_01, stockText("Epub_Tv_UseGamePad"));
    m_curtain.setText(G::T_Info_02, ownText("Own_Manual_TvCurtain"));
    m_curtain.setText(G::T_Info_03, ownText("Own_Manual_BackForward"));
    m_curtain.setText(G::T_Info_04, stockText("Epub_Tv_ZoomInOut"));
    m_curtain.emit(quads, x, y);
}

bool ManualScreen::moving(double now) const
{
    auto running = [&](double at, const browser_ui::Layout& layout, int animation) { return framesSince(at, now) < framesOf(layout, animation); };
    return running(m_activeAt, M::kLayout, M::Anim_FrameOut) || running(m_hiddenAt, M::kLayout, M::Anim_FrameOut)
        || running(m_depthAt, M::kLayout, M::Anim_FrameInTo2) || m_press.running(now) || running(m_tocAt, C::kLayout, C::Anim_Out)
        || running(m_tocDecidedAt, I::kLayout, I::Anim_Decide) || running(m_limitAt, C::kLayout, C::Anim_IndicatorLimit)
        || framesSince(m_limitAt, now) < framesOf(C::kLayout, C::Anim_IndicatorLimit) + framesOf(C::kLayout, C::Anim_IndicatorRelease)
        || running(m_guideAt, G::kLayout, G::Anim_Info_In);
}

} // namespace BiscottiWeb
