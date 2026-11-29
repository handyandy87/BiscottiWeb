#include "Messages.h"

#include "InlineEdit.h"

#include "BtnSwkbdInlineCopipe.h"
#include "InlineInput.h"
#include "InlineInputOverlay.h"

#include <algorithm>

namespace BiscottiWeb {

namespace {

namespace I = browser_ui::InlineInput;
namespace O = browser_ui::InlineInputOverlay;
namespace B = browser_ui::BtnSwkbdInlineCopipe;

float frames(const browser_ui::Layout& layout, int animation)
{
    return static_cast<float>(layout.animations[animation].frames);
}

// Both layouts are the GamePad's size, drawn with their roots at its middle.
constexpr float kMiddleX = 854 / 2.0f;
constexpr float kMiddleY = 480 / 2.0f;

} // namespace

InlineEdit::InlineEdit()
    : m_input(I::kLayout)
    , m_overlay(O::kLayout)
    , m_rest(O::kLayout)
{
    m_rest.animate(O::Anim_InBoard);
}

InlineEdit::Button InlineEdit::hit(int x, int y)
{
    auto& rest = m_rest;
    for (auto [pane, button] : { std::pair { O::L_Copy, Button::Copy }, std::pair { O::L_Paste, Button::Paste } }) {
        Scene* part = rest.part(pane);
        if (part && part->paneRect(B::B_BtnOption_02, rest.origin(pane, kMiddleX, kMiddleY)).contains(x, y))
            return button;
    }
    return Button::None;
}

bool InlineEdit::moving(double now) const
{
    return m_model.moving(now, frames(O::kLayout, O::Anim_InBoard), frames(O::kLayout, O::Anim_OutBoard),
        frames(O::kLayout, O::Anim_StringSelectionInBoard), frames(B::kLayout, B::Anim_Decide));
}

void InlineEdit::poseButton(Scene* button, Button which, bool valid, double now)
{
    if (!button)
        return;
    button->setText(B::T_BtnOption_02, which == Button::Copy ? stockText("Keyboard_CopyBtn") : stockText("Keyboard_PasteBtn"));
    if (!valid)
        button->animate(B::Anim_Invalid);
    else if (m_model.pressed() == which)
        button->animate(B::Anim_TouchOn);
    else if (m_model.decided() == which && m_model.decideFrame(now) < frames(B::kLayout, B::Anim_Decide))
        button->animate(B::Anim_Decide, m_model.decideFrame(now));
}

void InlineEdit::emit(std::vector<Quad>& quads, double now)
{
    float out = frames(O::kLayout, O::Anim_OutBoard);
    if (!m_model.showing(now, out))
        return;
    bool up = m_model.up();
    float at = std::min(m_model.frame(now), frames(O::kLayout, up ? O::Anim_InBoard : O::Anim_OutBoard));
    float selection = std::min(m_model.selectionFrame(now), frames(O::kLayout, O::Anim_StringSelectionInBoard));
    m_input.reset();
    m_overlay.reset();
    m_input.animate(up ? I::Anim_InBoard : I::Anim_OutBoard, at);
    m_overlay.animate(up ? O::Anim_InBoard : O::Anim_OutBoard, at);
    // The label rests hidden until there's been a selection.
    if (m_model.everSelected()) {
        bool selected = m_model.selected();
        m_input.animate(selected ? I::Anim_StringSelectionInBoard : I::Anim_StringSelectionOutBoard, selection);
        m_overlay.animate(selected ? O::Anim_StringSelectionInBoard : O::Anim_StringSelectionOutBoard, selection);
    }
    m_overlay.setText(O::T_StringSelection, stockText("Keyboard_Inline_SelectingText"));
    poseButton(m_overlay.part(O::L_Copy), Button::Copy, m_copyValid, now);
    poseButton(m_overlay.part(O::L_Paste), Button::Paste, m_pasteValid, now);
    m_input.emit(quads, kMiddleX, kMiddleY);
    m_overlay.emit(quads, kMiddleX, kMiddleY);
}

} // namespace BiscottiWeb
