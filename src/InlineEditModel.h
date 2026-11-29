// The strip over swkbd's keys while a page field is edited in place, InlineInput with
// InlineInputOverlay on it: when it comes and goes, when the selection label shows, and what a
// finger on Copy or Paste does. swkbd draws its word suggestions over the same row, so a tap on
// a button waits to see whether the keys took it. Times are milliseconds, at 60 frames a second.

#pragma once

#include <algorithm>

namespace BiscottiWeb {

class InlineEditModel {
public:
    static constexpr double kFramesPerMs = 60 / 1000.0;
    // How long a tap on a button waits for the typed text to change before it counts as Copy or Paste.
    static constexpr double kSettleMs = 250;

    enum class Button {
        None,
        Copy,
        Paste,
    };

    enum class Settle {
        None,
        // The waiting tap is now the button's.
        Chose,
        // The text changed while it waited, so the keys took the tap, as a suggestion's pick.
        Keys,
    };

    // Once an input pass: whether the keys alone are up, and whether all their text is selected.
    // True when either changed.
    bool update(bool keysUp, bool selected, double now)
    {
        bool changed = false;
        if (keysUp != m_up) {
            m_up = keysUp;
            m_upAt = now;
            changed = true;
            if (!keysUp) {
                m_held = m_elsewhere = false;
                m_pending = Button::None;
            }
        }
        selected = selected && keysUp;
        if (selected != m_selected) {
            m_selected = selected;
            m_selectedAt = now;
            m_everSelected = true;
            changed = true;
        }
        return changed;
    }

    bool up() const { return m_up; }
    bool selected() const { return m_selected; }
    // Whether the selection label has come in at all, since it rests hidden until it does.
    bool everSelected() const { return m_everSelected; }

    // How far into In (while up) or Out the strip is, and into StringSelectionIn or Out the label.
    float frame(double now) const { return since(m_upAt, now); }
    float selectionFrame(double now) const { return since(m_selectedAt, now); }
    // How far into Decide the button last chosen is, and which it was.
    float decideFrame(double now) const { return since(m_decidedAt, now); }
    Button decided() const { return m_decided; }

    bool showing(double now, float outFrames) const { return m_up || frame(now) < outFrames; }
    // Whether the next frame looks different from this one.
    bool moving(double now, float inFrames, float outFrames, float selectionFrames, float decideFrames) const
    {
        return frame(now) < (m_up ? inFrames : outFrames) || (m_everSelected && selectionFrame(now) < selectionFrames)
            || (m_decided != Button::None && decideFrame(now) < decideFrames);
    }

    // A finger: down with the button under it, None for anywhere else, or lifted, where under
    // doesn't count. A touch that starts on a button is the strip's until it lifts, and the button
    // shows pressed while the finger is on it; one that starts anywhere else goes to the keys.
    // Lifting with the finger last on the button it started on waits on that button, if it's
    // valid, for settle to say whether it's the button's. serial counts the changes to the typed
    // text. Returns whether the touch started on a button.
    bool touch(bool down, Button under, bool copyValid, bool pasteValid, double now, unsigned serial)
    {
        if (!m_up) {
            m_held = m_elsewhere = false;
            return false;
        }
        if (down) {
            if (!m_held && !m_elsewhere) {
                if (under == Button::None) {
                    m_elsewhere = true;
                    return false;
                }
                m_held = true;
                m_heldButton = under;
            }
            m_over = m_held && under == m_heldButton;
            return m_held;
        }
        bool took = m_held;
        if (m_held && m_over && valid(m_heldButton, copyValid, pasteValid)) {
            m_pending = m_heldButton;
            m_pendingAt = now;
            m_pendingSerial = serial;
        }
        m_held = m_elsewhere = m_over = false;
        return took;
    }
    // Once an input pass: a waiting tap goes to the keys if the text changed since it lifted, and
    // to its button once kSettleMs passes without a change.
    Settle settle(double now, unsigned serial, Button& chose)
    {
        chose = Button::None;
        if (m_pending == Button::None)
            return Settle::None;
        if (serial != m_pendingSerial) {
            m_pending = Button::None;
            return Settle::Keys;
        }
        if (now - m_pendingAt < kSettleMs)
            return Settle::None;
        chose = m_decided = m_pending;
        m_decidedAt = now;
        m_pending = Button::None;
        return Settle::Chose;
    }
    bool waiting() const { return m_pending != Button::None; }
    // The button showing pressed, for a finger still on the one it started on.
    Button pressed() const { return m_held && m_over ? m_heldButton : Button::None; }

    static bool valid(Button button, bool copyValid, bool pasteValid)
    {
        return (button == Button::Copy && copyValid) || (button == Button::Paste && pasteValid);
    }

private:
    static float since(double from, double now) { return static_cast<float>(std::max(0.0, now - from) * kFramesPerMs); }

    bool m_up { false };
    double m_upAt { -1e9 };
    bool m_selected { false };
    bool m_everSelected { false };
    double m_selectedAt { -1e9 };
    bool m_held { false };
    bool m_elsewhere { false };
    bool m_over { false };
    Button m_heldButton { Button::None };
    Button m_pending { Button::None };
    double m_pendingAt { 0 };
    unsigned m_pendingSerial { 0 };
    Button m_decided { Button::None };
    double m_decidedAt { -1e9 };
};

} // namespace BiscottiWeb
