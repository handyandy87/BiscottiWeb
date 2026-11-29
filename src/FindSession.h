// Find on the page: a term, how many places it's in and which one is selected. The engine's side
// goes through FindEngine, a Tab on the console and a fake on the Mac. Biscotti Web's own, since
// the console browser has no find.

#pragma once

#include <string>

namespace BiscottiWeb {

class FindEngine {
public:
    virtual ~FindEngine() = default;
    // How many places the term is in, up to FindSession::kMost.
    virtual unsigned count(const std::string& term) = 0;
    // Selects the next place after the selection, or the one before it, wrapping. False when none.
    virtual bool next(const std::string& term, bool forward) = 0;
    virtual void clear() = 0;
};

class FindSession {
public:
    // The count stops here, and the label says so.
    static constexpr unsigned kMost = 999;
    // A count marks every place and repaints, so Next and Previous count again at most this often.
    static constexpr double kRecountMs = 1000;

    // Starts on a term at now, in ms: counts it and selects the first place. False for an empty term
    // or no place at all, which still leaves the bar up to say so.
    bool begin(FindEngine& engine, const std::string& term, double now)
    {
        end(engine);
        if (term.empty())
            return false;
        m_active = true;
        m_term = term;
        m_hits = engine.count(term);
        m_countedAt = now;
        m_index = 0;
        if (!m_hits || !engine.next(term, true))
            return false;
        m_index = 1;
        return true;
    }

    // Next or previous place at now, wrapping past either end. False when there is none. It counts
    // again first, since the page can have gained or lost text since, when the last count is
    // kRecountMs old, found nothing, or the next place isn't there.
    bool step(FindEngine& engine, bool forward, double now)
    {
        if (!m_active)
            return false;
        bool counted = !m_hits || now - m_countedAt >= kRecountMs;
        if (counted)
            recount(engine, now);
        bool found = m_hits && engine.next(m_term, forward);
        if (!found && !counted) {
            recount(engine, now);
            found = m_hits && engine.next(m_term, forward);
        }
        if (!found)
            return false;
        if (!m_index)
            m_index = forward ? 1 : m_hits;
        else if (forward)
            m_index = m_index >= m_hits ? 1 : m_index + 1;
        else
            m_index = m_index <= 1 ? m_hits : m_index - 1;
        return true;
    }

    void end(FindEngine& engine)
    {
        if (m_active)
            engine.clear();
        m_active = false;
        m_term.clear();
        m_hits = m_index = 0;
    }

    bool active() const { return m_active; }
    const std::string& term() const { return m_term; }
    unsigned hits() const { return m_hits; }
    // Which place is selected, from 1, or 0 for none.
    unsigned index() const { return m_index; }

    // "3/12", "3/999+" when the count ran out, "0/0" for no place.
    std::string label() const
    {
        std::string text = std::to_string(m_index) + "/" + std::to_string(m_hits);
        return m_hits >= kMost ? text + "+" : text;
    }

private:
    void recount(FindEngine& engine, double now)
    {
        m_hits = engine.count(m_term);
        m_countedAt = now;
        if (m_index > m_hits)
            m_index = m_hits;
    }

    bool m_active { false };
    std::string m_term;
    unsigned m_hits { 0 };
    unsigned m_index { 0 };
    double m_countedAt { 0 };
};

} // namespace BiscottiWeb
