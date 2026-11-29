#include "Dropdown.h"

#include "BtnDropdownList.h"
#include "BtnScrollBar_00.h"
#include "DropdownList.h"
#include "MaskBlack.h"

#include <algorithm>
#include <optional>

namespace BiscottiWeb {

namespace {

namespace D = browser_ui::DropdownList;
namespace R = browser_ui::BtnDropdownList;
namespace S = browser_ui::BtnScrollBar_00;
namespace M = browser_ui::MaskBlack;

constexpr double kFramesPerMs = 60 / 1000.0;
constexpr float kRootX = DropdownGeometry::kCenterX;
constexpr float kRootY = DropdownGeometry::kCenterY;
// The window's frame is 286 px tall in the layout, around three rows.
constexpr float kWindowHeight = 286;

} // namespace

Dropdown::Dropdown()
    : m_list(D::kLayout)
    , m_thumb(S::kLayout)
    , m_mask(M::kLayout)
{
    for (int row = 0; row < DropdownGeometry::kRows; ++row)
        m_rows.push_back(std::make_unique<Scene>(R::kLayout));
}

void Dropdown::update(const std::vector<Biscotti::PopupItem>& items, int chosen, int highlight, int top, bool picked, int held, bool thumb, double now)
{
    if (!items.empty()) {
        if (!m_open) {
            m_kind = Kind::In;
            m_start = now;
            m_press.clear();
        }
        m_open = true;
        m_items = items;
        m_chosen = chosen;
        m_highlight = highlight;
        m_top = top;
        m_held = held;
        m_thumbHeld = thumb;
        m_press.update(thumb ? kThumbKey : held, -1, now);
    } else if (m_open) {
        m_open = false;
        m_kind = picked ? Kind::OutYes : Kind::OutNo;
        m_start = now;
        // A row a touch picked plays Decide going out, and so does the one A picked.
        int decided = picked ? (m_held >= 0 ? m_held : m_highlight) : -1;
        m_held = -1;
        m_thumbHeld = false;
        m_press.update(-1, decided, now);
    } else
        m_press.update(-1, -1, now);
}

int Dropdown::animation() const
{
    return m_kind == Kind::In ? D::Anim_InB : m_kind == Kind::OutYes ? D::Anim_OutYesB : D::Anim_OutNoB;
}

float Dropdown::frame(double now) const
{
    float frames = static_cast<float>(D::kLayout.animations[animation()].frames);
    return std::min(frames, static_cast<float>(std::max(0.0, now - m_start) * kFramesPerMs));
}

bool Dropdown::moving(double now) const
{
    return frame(now) < D::kLayout.animations[animation()].frames || m_press.running(now);
}

bool Dropdown::showing(double now) const
{
    return m_open || moving(now);
}

void Dropdown::emit(std::vector<Quad>& quads, double now)
{
    if (!showing(now) || m_items.empty())
        return;
    float at = frame(now);
    DropdownGeometry geometry(static_cast<int>(m_items.size()));
    int top = geometry.clampTop(m_top);

    int mask = m_kind == Kind::In ? M::Anim_In : M::Anim_Out;
    m_mask.reset();
    m_mask.animate(mask, std::min<float>(at, M::kLayout.animations[mask].frames));
    m_mask.emit(quads, kRootX, kRootY);

    m_list.reset();
    m_list.animate(animation(), at);
    for (int pane : { int(D::WF_TextWindow_00), int(D::W_TextWindow_00), int(D::WS_TextWindow_00) })
        m_list.setHeight(pane, kWindowHeight + (geometry.rows() - 3) * DropdownGeometry::kPitch);
    m_list.setVisible(D::N_BtnOK, false);
    if (Scene* bar = m_list.part(D::L_ScrollBar)) {
        bar->reset();
        bar->animate(S::Anim__0);
        bar->animate(S::Anim_In);
        bar->setVisible(S::N_SlideButton, false);
    }
    m_list.setVisible(D::L_ScrollBar, geometry.scrolls());
    m_list.emit(quads, kRootX, kRootY);

    // The rows follow the window in and out by its alpha, the way the layout's N_BtnRoot does.
    float alpha = m_list.alpha(D::N_BtnRoot) / 255;
    for (int row = 0; row < geometry.rows(); ++row) {
        int index = top + row;
        auto& item = m_items[index];
        Scene& button = *m_rows[row];
        button.reset();
        bool group = item.kind != Biscotti::PopupItem::Kind::Option;
        button.setText(R::T_Btn_00, item.kind == Biscotti::PopupItem::Kind::Separator ? std::string() : item.text);
        // An option row's button stays hidden until SetBtnCheck shows it.
        if (group)
            button.animate(item.enabled ? R::Anim_Group : R::Anim_GroupInvalid);
        else {
            button.animate(R::Anim_SetBtnCheck);
            if (!item.enabled)
                button.animate(R::Anim_Invalid);
        }
        if (!group && index == m_chosen)
            button.animate(R::Anim_CheckOn);
        using Kind = PressMotion::Kind;
        auto animationOf = [](Kind kind) { return kind == Kind::Select ? R::Anim_Select : kind == Kind::Unselect ? R::Anim_Unselect : R::Anim_Decide; };
        std::optional<PressMotion::Pose> pose;
        if (m_motion && !group && item.enabled)
            pose = m_press.pose(index, now, [&](Kind kind) { return static_cast<float>(R::kLayout.animations[animationOf(kind)].frames); });
        // The cursor's row keeps Select; with the state motion off a touch's row does too.
        if (pose)
            button.animate(animationOf(pose->kind), pose->frame);
        else if (!group && item.enabled && (index == m_highlight || (!m_motion && index == m_held)))
            button.animate(R::Anim_Select);
        size_t first = quads.size();
        button.emit(quads, static_cast<float>(geometry.rowX()), static_cast<float>(geometry.rowY(row)));
        if (alpha < 1) {
            for (size_t at = first; at < quads.size(); ++at) {
                for (auto& corner : quads[at].color)
                    corner[3] *= alpha;
            }
        }
    }

    if (geometry.scrolls()) {
        PanePoint bar = m_list.origin(D::L_ScrollBar, kRootX, kRootY);
        m_thumb.reset();
        m_thumb.animate(S::Anim_In);
        {
            using Kind = PressMotion::Kind;
            auto animationOf = [](Kind kind) { return kind == Kind::Select ? S::Anim_Select : S::Anim_Unselect; };
            if (m_motion) {
                auto pose = m_press.pose(kThumbKey, now, [&](Kind kind) { return static_cast<float>(S::kLayout.animations[animationOf(kind)].frames); });
                if (pose && pose->kind != Kind::Decide)
                    m_thumb.animate(animationOf(pose->kind), pose->frame);
            } else if (m_thumbHeld)
                m_thumb.animate(S::Anim_Select);
        }
        m_thumb.setVisible(S::N_Root, false);
        m_thumb.setVisible(S::N_ScrollBar, false);
        m_thumb.emit(quads, bar.x, static_cast<float>(geometry.thumbY(top)));
    }
}

} // namespace BiscottiWeb
