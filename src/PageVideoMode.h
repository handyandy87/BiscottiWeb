// What one page's window.wiiu.videoplayer says and asks for. The page's calls come in from its own
// script, so they only note what was asked: the loop reads them with take() and does them, and
// tells this where the full-screen player stands with update().

#pragma once

#include "VideoMode.h"

#include <vector>

namespace BiscottiWeb {

class PageVideoMode : public Biscotti::VideoMode::Driver {
public:
    struct Requests {
        // A mode of 0 or 1 the page set, -1 for none.
        int viewMode { -1 };
        bool end { false };
        // Asked while the player was closed with a video playing: open it first, then apply the rest.
        bool open { false };
    };

    // One wiiu.videoplayer call, for the loop's log.
    struct Call {
        const char* name { "" };
        int mode { -1 };
        bool accepted { false };
    };

    // Whether the page has a video playing that a call could open the player on. The loop says so
    // each pass while the player is closed.
    void setCandidate(bool candidate) { m_candidate = candidate; }

    // The full-screen player has this page's video, and has it on the TV alone or not. Closed, it
    // forgets what the page asked for.
    void update(bool open, bool tvOnly)
    {
        m_open = open;
        m_tvOnly = open && tvOnly;
        if (!open)
            m_requests = { };
    }

    // A call made while the player is closed that no player was opened for: it was asked of no
    // player, so it doesn't wait for the next one.
    void dropUnserved() { update(false, false); }

    std::vector<Call> takeCalls()
    {
        std::vector<Call> taken;
        taken.swap(m_calls);
        return taken;
    }

    // The request to open the player, if a call made one since the last pass. The mode and end it
    // carried stay for take() once the player is up.
    bool takeOpen()
    {
        bool wanted = m_requests.open;
        m_requests.open = false;
        return wanted;
    }

    Requests take()
    {
        Requests taken = m_requests;
        m_requests = { };
        return taken;
    }

    // A mode just set reads back as set, before the loop gets to it.
    int viewMode() override
    {
        if (!m_open)
            return m_requests.open && m_requests.viewMode >= 0 ? m_requests.viewMode : 0;
        return m_requests.viewMode >= 0 ? m_requests.viewMode : (m_tvOnly ? 1 : 0);
    }

    void setViewMode(int mode) override
    {
        bool valid = mode == 0 || mode == 1;
        bool accepted = valid && (m_open || m_candidate);
        if (accepted) {
            m_requests.viewMode = mode;
            m_requests.open = !m_open;
        }
        m_calls.push_back({ "viewMode", mode, accepted });
    }

    bool end() override
    {
        bool accepted = m_open || m_candidate;
        if (accepted) {
            m_requests.end = true;
            m_requests.open = !m_open;
        }
        m_calls.push_back({ "end", -1, accepted });
        return accepted;
    }

private:
    bool m_open { false };
    bool m_tvOnly { false };
    bool m_candidate { false };
    std::vector<Call> m_calls;
    Requests m_requests;
};

} // namespace BiscottiWeb
