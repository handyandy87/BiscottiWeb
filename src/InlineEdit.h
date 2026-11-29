// The strip over swkbd's keys on the GamePad while a page field is edited in place: InlineInput's
// window and shadow with InlineInputOverlay's Copy and Paste buttons (BtnSwkbdInlineCopipe) and its
// Keyboard_Inline_SelectingText label, timed by InlineEditModel.h.

#pragma once

#include "InlineEditModel.h"
#include "Scene.h"

#include <vector>

namespace BiscottiWeb {

class InlineEdit {
public:
    using Button = InlineEditModel::Button;

    InlineEdit();

    InlineEditModel& model() { return m_model; }
    const InlineEditModel& model() const { return m_model; }
    // Which button is at a point on the GamePad, from where they rest with the strip in.
    Button hit(int x, int y);
    void setValid(bool copy, bool paste)
    {
        m_copyValid = copy;
        m_pasteValid = paste;
    }
    bool copyValid() const { return m_copyValid; }
    bool pasteValid() const { return m_pasteValid; }
    bool moving(double now) const;
    void emit(std::vector<Quad>&, double now);

private:
    void poseButton(Scene* button, Button which, bool valid, double now);

    InlineEditModel m_model;
    Scene m_input;
    Scene m_overlay;
    // The overlay at rest with the strip in, for hit().
    Scene m_rest;
    bool m_copyValid { false };
    bool m_pasteValid { false };
};

} // namespace BiscottiWeb
