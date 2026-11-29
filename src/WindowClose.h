// The tabs whose page called window.close(), kept until the loop comes round so the tab goes after
// the page's script has returned. Apart from the session so the Mac can test it.
#pragma once

#include <algorithm>
#include <utility>
#include <vector>

namespace BiscottiWeb {

class WindowCloseQueue {
public:
    // A page can call it more than once before the loop gets there. True for the first.
    bool request(int pageId)
    {
        if (std::find(m_pages.begin(), m_pages.end(), pageId) != m_pages.end())
            return false;
        m_pages.push_back(pageId);
        return true;
    }

    // The tabs to close now, in the order they asked. The queue is empty after.
    std::vector<int> take() { return std::exchange(m_pages, { }); }

    bool empty() const { return m_pages.empty(); }

private:
    std::vector<int> m_pages;
};

} // namespace BiscottiWeb
