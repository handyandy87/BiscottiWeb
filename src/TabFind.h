// FindSession's engine on the console: a Tab's own find.

#pragma once

#include "BiscottiBrowsing.h"
#include "FindSession.h"

namespace BiscottiWeb {

class TabFind : public FindEngine {
public:
    explicit TabFind(Biscotti::Tab& tab)
        : m_tab(tab)
    {
    }

    unsigned count(const std::string& term) override { return m_tab.findCount(term); }
    bool next(const std::string& term, bool forward) override { return m_tab.findNext(term, forward); }
    void clear() override { m_tab.clearFind(); }

private:
    Biscotti::Tab& m_tab;
};

} // namespace BiscottiWeb
