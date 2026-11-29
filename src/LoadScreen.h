// The console browser's AppLoading on the TV: the logo and the spinner over the whole screen from
// when the browser comes up until the first page has loaded, then a fade out. The TV's progress bar,
// empty, is over it at the top while it shows.

#pragma once

#include "LoadScreenTimer.h"
#include "Scene.h"

namespace BiscottiWeb {

class LoadScreen {
public:
    // japanese keeps the layout's Japanese logo, which is what it rests on; any other region gets the English one.
    explicit LoadScreen(bool japanese);

    void start(double now) { m_timer.start(now); }
    // The start's work is done and the first page is next: its wait begins now.
    void rearm(double now) { m_timer.rearm(now); }
    // The first page finished loading, or failed.
    void ready(double now) { m_timer.ready(now); }
    bool visible(double now) { return m_timer.visible(now); }
    // How long it was up, for the log, once it has been.
    double shownFor(double now) const { return m_timer.shownFor(now); }
    bool leaving(double now) { return m_timer.phase(now) == LoadScreenTimer::Phase::Leaving; }
    // Adds the quads with the layout's root at x, y on the TV, posed for now.
    void emit(std::vector<Quad>&, float x, float y, double now);

private:
    Scene m_scene;
    Scene m_bar;
    LoadScreenTimer m_timer;
    bool m_japanese { false };
};

} // namespace BiscottiWeb
