// The toolbar the console browser swaps in while text is selected, ToolbarRs: Copy and Search across
// the bottom of the GamePad, sliding in and out where the toolbar goes.

#pragma once

#include "Messages.h"

#include "Scene.h"
#include "StateMotion.h"

#include <string>

namespace BiscottiWeb {

class SelectionBar {
public:
    enum class Button {
        None,
        Copy,
        Search,
    };

    SelectionBar();

    void show(double now);
    // After Copy or Search, that button plays Decide as the bar goes.
    void hide(Button chose, double now);
    // Up, or on its way in or out.
    bool showing(double now) const;
    bool moving(double now) const;
    // The button under x, y on the GamePad while it's up.
    Button hit(int x, int y) const;
    void setPressed(Button pressed) { m_pressed = pressed; }
    // A button used with the bar staying up, which plays Decide. hide() does the same for the one
    // that took the bar away.
    void use(Button used) { m_used = used; }
    // Off, a button held shows Select and the one hide() names plays Decide, with nothing between.
    // BISCOTTI_WEB_STATE_MOTION.
    void setStateMotion(bool on) { m_motion = on; }
    // What the two buttons say, Copy and Search until given others. The find bar uses them as
    // Previous and Next.
    void setLabels(std::string copy, std::string search)
    {
        m_copyLabel = std::move(copy);
        m_searchLabel = std::move(search);
    }
    void emit(std::vector<Quad>&, double now);

private:
    float frame(double now) const;
    float frames() const;

    Scene m_scene;
    // Posed at rest, for hit().
    Scene m_rest;
    PanePoint m_at;
    bool m_up { false };
    Button m_pressed { Button::None };
    Button m_chose { Button::None };
    // Each button's Select, Unselect and Decide, keyed by its Button, and which one was used since
    // the last emit.
    PressMotion m_press;
    Button m_used { Button::None };
    bool m_motion { true };
    double m_start { -1e9 };
    std::string m_copyLabel { stockText("TextSelection_Copy") };
    std::string m_searchLabel { stockText("TextSelection_Search") };
};

} // namespace BiscottiWeb
