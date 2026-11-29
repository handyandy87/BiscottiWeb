// The touch ripples of the console browser's TouchEffect layouts: one comes up where a tap lands,
// on both screens, and plays its Emit animation once. A few can overlap when taps come fast.
// Everything here is plain numbers, so the Mac checks the timing.

#pragma once

#include <cstddef>
#include <vector>

namespace BiscottiWeb {

// Where a tap landed on each screen. The TV has no ripple for a tap that landed outside the page it
// mirrors.
struct Ripple {
    double padX { 0 };
    double padY { 0 };
    bool onTv { false };
    double tvX { 0 };
    double tvY { 0 };
    double start { 0 };
};

class RippleTimer {
public:
    // frames is how long Emit runs, in the browser's 60 a second.
    explicit RippleTimer(double frames)
        : m_frames(frames)
    {
    }

    // The most that play at once, the newest kept.
    static constexpr size_t kMost = 4;

    void tap(const Ripple& ripple)
    {
        m_live.push_back(ripple);
        if (m_live.size() > kMost)
            m_live.erase(m_live.begin());
    }

    // How far a ripple is into Emit at now, in frames.
    static double frameAt(const Ripple& ripple, double now) { return (now - ripple.start) * 60 / 1000; }

    // Drops the ripples whose Emit is over at now, and says whether any are left.
    bool active(double now)
    {
        std::erase_if(m_live, [&](const Ripple& ripple) { return frameAt(ripple, now) >= m_frames; });
        return !m_live.empty();
    }

    const std::vector<Ripple>& live() const { return m_live; }

private:
    double m_frames;
    std::vector<Ripple> m_live;
};

} // namespace BiscottiWeb
