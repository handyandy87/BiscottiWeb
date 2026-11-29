// The manual's own parts while manual.html is up: on the GamePad ToolbarMnl in the browser
// toolbar's place, with Contents, Close and Back, and Toc with a TocItem a heading over a dimmed
// page; on the TV Curtain_2's key guide, labeled with Biscotti Web's own controls. The browser says
// what to show and routes the input; this poses and draws.

#pragma once

#include "ManualModel.h"
#include "Scene.h"
#include "StateMotion.h"

#include <memory>
#include <vector>

namespace BiscottiWeb {

class ManualScreen {
public:
    ManualScreen();
    ~ManualScreen();

    void setHeadings(std::vector<ManualHeading>);
    const std::vector<ManualHeading>& headings() const { return m_headings; }

    // The toolbar slides in at enter and out at leave. While it's down, nothing of the manual draws.
    void enter(double now);
    void leave(double now);
    bool active() const { return m_active; }
    // The left stick's hidden toolbar takes this one off the same way.
    void setHidden(bool hidden, double now);
    // How many jumps Back can undo. Back slides in beside Close over FrameInTo2 at the first one
    // and back out at none.
    void setDepth(int depth, double now);
    int depth() const { return m_depth; }

    // The toolbar button under a GamePad point, None for none or while it's hidden.
    ManualButton hit(int x, int y) const;
    // A touch holding a button down, and one used as it lifted, for Select, Decide and Unselect.
    void setPressed(ManualButton button, double now);
    void decided(ManualButton button, double now);
    // A GamePad button used one, KeyDecide.
    void keyed(ManualButton button, double now);

    // The contents: In opens it with the cursor on the first row, Out closes it.
    void openToc(double now);
    void closeToc(double now);
    bool tocOpen() const { return m_tocOpen; }
    TocList& toc() { return m_list; }
    // What a GamePad point lands on with the contents up: a row's index, or one of these.
    static constexpr int kTocNone = -1;
    static constexpr int kTocClose = -2;
    static constexpr int kTocOutside = -3;
    int tocHit(int x, int y) const;
    // Whether a point is in the list's scroll area, where a drag scrolls the rows.
    bool inTocScroll(int x, int y) const;
    // A row used plays Decide.
    void tocDecided(int row, double now);
    // The indicator shows Limit while a scroll pushes at an end.
    void tocLimit(double now);

    // The TV's guide, shown with the manual and taken off with X.
    void setGuide(bool on, double now);
    bool guide() const { return m_guide; }

    // GamePad quads with its 854x480 view, the TV's with Curtain_2's root at x, y.
    void emitGamePad(std::vector<Quad>&, double now);
    void emitTv(std::vector<Quad>&, float x, float y, double now);
    // Whether the next frame draws something new.
    bool moving(double now) const;

private:
    void poseToolbar(double now);
    void poseToc(double now);
    float framesSince(double at, double now) const;

    std::vector<ManualHeading> m_headings;
    bool m_active { false };
    double m_activeAt { -1e9 };
    bool m_hidden { false };
    double m_hiddenAt { -1e9 };
    int m_depth { 0 };
    double m_depthAt { -1e9 };
    ManualButton m_pressed { ManualButton::None };
    PressMotion m_press;

    bool m_tocOpen { false };
    double m_tocAt { -1e9 };
    TocList m_list;
    int m_tocDecided { -1 };
    double m_tocDecidedAt { -1e9 };
    double m_limitAt { -1e9 };

    bool m_guide { false };
    double m_guideAt { -1e9 };

    Scene m_toolbar;
    Scene m_tocScene;
    Scene m_close;
    Scene m_curtain;
    std::vector<std::unique_ptr<Scene>> m_items;
};

} // namespace BiscottiWeb
