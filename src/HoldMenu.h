// The long-press menu on the GamePad, drawn from the console browser's ContextMenu with its rows of
// BtnBasic_00 over the page as it is, with no dim: In as it opens, OutYes after a pick and OutNo when
// it's closed.
#pragma once

#include "HoldMenuModel.h"
#include "Scene.h"
#include "StateMotion.h"

namespace BiscottiWeb {

class HoldMenu {
public:
    HoldMenu();

    ContextMenu& model() { return m_model; }
    void open(std::vector<MenuItem>, double now);
    // After the model picked or closed, so the rows it showed go out the way the answer says.
    void leave(bool chose, double now);
    // Up, or still on its way out.
    bool showing(double now) const;
    bool moving(double now) const;
    void emit(std::vector<Quad>&, double now);
    // Off, the row a finger holds shows Select and the one picked keeps it going out. BISCOTTI_WEB_STATE_MOTION.
    void setStateMotion(bool on) { m_motion = on; }

private:
    enum class Kind { In, OutYes, OutNo };
    float frame(double now) const;
    float frames() const;

    ContextMenu m_model;
    // The window and the rows go in two scenes, since the rows move with how many there are and
    // the window stays about the middle.
    Scene m_window;
    Scene m_rows;
    std::vector<MenuItem> m_shown;
    int m_cursor { -1 };
    Kind m_kind { Kind::OutNo };
    double m_start { -1e9 };
    // Each row's Select, Unselect and Decide, keyed by its row. leave() says which row a pick used,
    // for the next emit to hand on.
    PressMotion m_press;
    bool m_motion { true };
    int m_decided { -1 };
};

} // namespace BiscottiWeb
