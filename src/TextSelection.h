// Selecting text on the page the console browser's way: touch and hold a word, slide to take in more,
// and Copy or Search come up along the bottom once the finger lifts. The engine's side goes through
// SelectionEngine, a Tab on the console and a fake on the Mac.

#pragma once

#include <string>

namespace BiscottiWeb {

class SelectionEngine {
public:
    virtual ~SelectionEngine() = default;
    // The word at x, y in view pixels, or with extend from the first word to the one there. False
    // when there's no text there that can be selected, like a link's.
    virtual bool selectAt(int x, int y, bool extend) = 0;
    virtual void clearSelection() = 0;
    virtual std::string selectedText() = 0;
};

class TextSelection {
public:
    enum class State {
        None,
        // The finger that started it is still down, and sliding takes in words.
        Sliding,
        // Copy and Search are up.
        Shown,
    };

    // A long press that had nothing for the menu, at x, y in view pixels. True when it selected the
    // word there.
    bool held(SelectionEngine& engine, int x, int y)
    {
        end(engine);
        if (!engine.selectAt(x, y, false))
            return false;
        m_state = State::Sliding;
        m_x = x;
        m_y = y;
        return true;
    }

    // While sliding, the selection runs from the first word to the one under x, y. Asks the engine
    // only when the point moved.
    void slide(SelectionEngine& engine, int x, int y)
    {
        if (m_state != State::Sliding || (x == m_x && y == m_y))
            return;
        m_x = x;
        m_y = y;
        engine.selectAt(x, y, true);
    }

    // The finger lifted: Copy and Search come up, unless nothing ended up selected.
    void lifted(SelectionEngine& engine)
    {
        if (m_state != State::Sliding)
            return;
        if (engine.selectedText().empty())
            end(engine);
        else
            m_state = State::Shown;
    }

    // For Copy or Search: the selected text, and the selection goes.
    std::string take(SelectionEngine& engine)
    {
        std::string text = m_state == State::Shown ? engine.selectedText() : std::string();
        end(engine);
        return text;
    }

    void end(SelectionEngine& engine)
    {
        if (m_state != State::None)
            engine.clearSelection();
        m_state = State::None;
    }

    // Lets go without asking the engine, for a tab that's gone or a page that left.
    void forget() { m_state = State::None; }

    State state() const { return m_state; }

private:
    State m_state { State::None };
    int m_x { 0 };
    int m_y { 0 };
};

} // namespace BiscottiWeb
