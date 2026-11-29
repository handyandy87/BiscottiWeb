// TextSelection's engine on the console: a Tab's own selection.

#pragma once

#include "BiscottiBrowsing.h"
#include "TextSelection.h"

namespace BiscottiWeb {

class TabSelection : public SelectionEngine {
public:
    explicit TabSelection(Biscotti::Tab& tab)
        : m_tab(tab)
    {
    }

    bool selectAt(int x, int y, bool extend) override { return m_tab.selectAt(x, y, extend); }
    void clearSelection() override { m_tab.clearSelection(); }
    std::string selectedText() override { return m_tab.selectedText(); }

private:
    Biscotti::Tab& m_tab;
};

} // namespace BiscottiWeb
