// A scene's quads kept between frames, for a scene that changes only when it's posed. The quads
// point at the scene's text images, so a scene gets emitted through one only, and goes stale()
// every time it's posed.

#pragma once

#include "Scene.h"

#include <vector>

namespace BiscottiWeb {

class SceneQuads {
public:
    // Marks the scene as posed, so the next emit() builds the quads again.
    void stale() { m_stale = true; }
    // Off, every emit() builds them again, as a scene emitted on its own would.
    void setKept(bool on) { m_kept = on; }
    // How many times the scene has been emitted into the cache.
    unsigned long builds() const { return m_builds; }

    void emit(std::vector<Quad>& quads, Scene& scene, float x, float y)
    {
        if (!m_kept) {
            scene.emit(quads, x, y);
            return;
        }
        if (m_stale || x != m_x || y != m_y) {
            m_quads.clear();
            scene.emit(m_quads, x, y);
            m_stale = false;
            m_x = x;
            m_y = y;
            ++m_builds;
        }
        quads.insert(quads.end(), m_quads.begin(), m_quads.end());
    }

private:
    std::vector<Quad> m_quads;
    bool m_stale { true };
    bool m_kept { true };
    float m_x { 0 };
    float m_y { 0 };
    unsigned long m_builds { 0 };
};

} // namespace BiscottiWeb
