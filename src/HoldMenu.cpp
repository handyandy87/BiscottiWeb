#include "HoldMenu.h"

#include "BtnBasic_00.h"
#include "ContextMenu.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace BiscottiWeb {

namespace {

namespace C = browser_ui::ContextMenu;
namespace B = browser_ui::BtnBasic_00;

constexpr double kFramesPerMs = 60 / 1000.0;
constexpr float kRootX = 427;
constexpr float kRootY = 240;
constexpr int kRowParts[] = { C::L_BtnMenu_00, C::L_BtnMenu_01, C::L_BtnMenu_02 };

} // namespace

HoldMenu::HoldMenu()
    : m_window(C::kLayout)
    , m_rows(C::kLayout)
{
}

void HoldMenu::open(std::vector<MenuItem> items, double now)
{
    m_shown = items;
    m_model.open(std::move(items));
    m_cursor = m_model.cursor();
    m_kind = Kind::In;
    m_start = now;
    m_press.clear();
    m_decided = -1;
}

void HoldMenu::leave(bool chose, double now)
{
    m_cursor = m_model.cursor();
    m_decided = chose ? m_cursor : -1;
    m_kind = chose ? Kind::OutYes : Kind::OutNo;
    m_start = now;
}

float HoldMenu::frames() const
{
    int animation = m_kind == Kind::In ? C::Anim_In : m_kind == Kind::OutYes ? C::Anim_OutYes : C::Anim_OutNo;
    return static_cast<float>(C::kLayout.animations[animation].frames);
}

float HoldMenu::frame(double now) const
{
    return std::min(frames(), static_cast<float>(std::max(0.0, now - m_start) * kFramesPerMs));
}

bool HoldMenu::showing(double now) const
{
    return m_model.isOpen() || frame(now) < frames();
}

bool HoldMenu::moving(double now) const
{
    return frame(now) < frames() || m_press.running(now);
}

void HoldMenu::emit(std::vector<Quad>& quads, double now)
{
    if (!showing(now) || m_shown.empty())
        return;
    int animation = m_kind == Kind::In ? C::Anim_In : m_kind == Kind::OutYes ? C::Anim_OutYes : C::Anim_OutNo;
    float at = frame(now);
    int count = std::min<int>(m_shown.size(), 3);

    // The window is three rows tall in the layout, 70 px less for each one fewer.
    m_window.reset();
    m_window.animate(animation, at);
    for (int pane : { int(C::WF_TextWindow_00), int(C::W_TextWindow_00), int(C::WS_TextWindow_00) })
        m_window.setHeight(pane, m_window.height(pane) - (3 - count) * ContextMenu::kPitch);
    for (int part : kRowParts)
        m_window.setVisible(part, false);
    m_window.emit(quads, kRootX, kRootY);

    // One row is the middle part, two the middle and bottom ones moved up half a row, three all.
    if (m_motion) {
        // A finger holding a row plays Select, then Decide if the pick used it or Unselect if not.
        m_press.update(m_model.isOpen() ? m_model.held() : -1, std::exchange(m_decided, -1), now);
    }
    m_rows.reset();
    m_rows.animate(animation, at);
    m_rows.setVisible(C::WF_TextWindow_00, false);
    m_rows.setVisible(C::W_TextWindow_00, false);
    m_rows.setVisible(C::WS_TextWindow_00, false);
    int first = count == 3 ? 0 : 1;
    for (int slot = 0; slot < 3; ++slot) {
        int row = slot - first;
        if (row < 0 || row >= count) {
            m_rows.setVisible(kRowParts[slot], false);
            continue;
        }
        Scene* button = m_rows.part(kRowParts[slot]);
        if (!button)
            continue;
        button->reset();
        button->setText(B::T_BtnBasic_00, menuText(m_shown[row].entry));
        using Kind = PressMotion::Kind;
        auto animationOf = [](Kind kind) { return kind == Kind::Select ? B::Anim_Select : kind == Kind::Unselect ? B::Anim_Unselect : B::Anim_Decide; };
        std::optional<PressMotion::Pose> pose;
        if (m_motion)
            pose = m_press.pose(row, now, [&](Kind kind) { return static_cast<float>(B::kLayout.animations[animationOf(kind)].frames); });
        // With the state motion on, a touch's press is the pose above and the cursor's row keeps Select.
        bool cursorRow = m_model.pressed() < 0 && m_model.cursor() == row;
        bool pressed = m_model.isOpen() ? cursorRow || (!m_motion && m_model.pressed() == row) : !m_motion && m_cursor == row;
        if (!m_shown[row].enabled)
            button->animate(B::Anim_Invalid);
        else if (pose)
            button->animate(animationOf(pose->kind), pose->frame);
        else if (pressed)
            button->animate(B::Anim_Select);
    }
    m_rows.emit(quads, kRootX, count == 2 ? kRootY - ContextMenu::kPitch / 2.0f : kRootY);
}

} // namespace BiscottiWeb
