#include "FieldCaret.h"

#include "FieldCaretModel.h"
#include "TextSWKBDdecorCursor.h"

namespace BiscottiWeb {

namespace {

namespace C = browser_ui::TextSWKBDdecorCursor;

} // namespace

FieldCaret::FieldCaret()
    : m_scene(C::kLayout)
{
}

float FieldCaret::height() const
{
    return m_scene.height(C::P_Cursor);
}

void FieldCaret::emit(std::vector<Quad>& quads, float x, float y, double now)
{
    m_scene.reset();
    m_scene.animate(C::Anim_Blink, static_cast<float>(caretBlinkFrame(now, m_movedAt, C::kLayout.animations[C::Anim_Blink].frames)));
    m_scene.emit(quads, x, y);
}

} // namespace BiscottiWeb
