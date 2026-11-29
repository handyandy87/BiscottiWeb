// A page's <select> list on the GamePad, drawn from the console browser's DropdownList: its window
// sized to the rows showing, a BtnDropdownList for each with the chosen one checked, the scroll bar
// and its thumb, over MaskBlack's dim. InB as it opens, OutYesB after a pick and OutNoB when it's
// closed. Where things sit comes from DropdownModel.h.
#pragma once

#include "DropdownModel.h"
#include "Scene.h"
#include "StateMotion.h"
#include "BiscottiBrowsing.h"

#include <memory>

namespace BiscottiWeb {

class Dropdown {
public:
    Dropdown();

    // The list as the shell has it now, with the row a finger is holding down, -1 for none, and
    // whether it's holding the thumb. An empty one after one that showed goes out, as a pick when
    // chosen says so.
    void update(const std::vector<Biscotti::PopupItem>&, int chosen, int highlight, int top, bool picked, int held, bool thumb, double now);
    // Off, a row or the thumb held shows Select and nothing follows. BISCOTTI_WEB_STATE_MOTION.
    void setStateMotion(bool on) { m_motion = on; }
    bool showing(double now) const;
    bool moving(double now) const;
    void emit(std::vector<Quad>&, double now);

private:
    enum class Kind { In, OutYes, OutNo };
    int animation() const;
    float frame(double now) const;

    Scene m_list;
    Scene m_thumb;
    Scene m_mask;
    std::vector<std::unique_ptr<Scene>> m_rows;
    std::vector<Biscotti::PopupItem> m_items;
    int m_chosen { -1 };
    int m_highlight { -1 };
    int m_top { 0 };
    bool m_open { false };
    Kind m_kind { Kind::OutNo };
    double m_start { -1e9 };
    // Each row's and the thumb's Select, Unselect and Decide, keyed by item index and kThumbKey.
    static constexpr int kThumbKey = 1 << 20;
    PressMotion m_press;
    bool m_motion { true };
    int m_held { -1 };
    bool m_thumbHeld { false };
};

} // namespace BiscottiWeb
