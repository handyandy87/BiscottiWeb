// The console browser's HomeNixSign on the TV: a crossed-out house in the top left corner that holds
// for about a second and fades.

#pragma once

#include "HomeNix.h"
#include "Scene.h"

namespace BiscottiWeb {

class HomeNixPane {
public:
    HomeNixPane();

    bool refuse(bool loading) { return m_timer.refuse(loading); }
    bool refusing() const { return m_timer.refusing(); }
    bool pressed(double now) { return m_timer.pressed(now); }
    bool visible(double now) const { return m_timer.visible(now); }
    void emit(std::vector<Quad>&, float x, float y, double now);

private:
    Scene m_scene;
    HomeNixTimer m_timer;
};

} // namespace BiscottiWeb
