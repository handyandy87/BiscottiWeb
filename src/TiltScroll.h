// The page scrolling as the GamePad tilts, started and ended with ZL and ZR together. The pose it
// is started in is the rest: tilting from there scrolls, faster the farther, and a small tilt does
// nothing. Plain numbers, so the Mac checks it; Browser.cpp reads the pad's accelerometer.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace BiscottiWeb {

inline double tiltDegrees(double accY, double accZ)
{
    return std::atan2(accY, -accZ) * 180.0 / 3.14159265358979323846;
}

class TiltScroll {
public:
    // deadDegrees is the tilt that does nothing, pixelsPerDegree how fast it scrolls past that, as
    // pixels a second for each degree, and maxSpeed the most.
    TiltScroll(double deadDegrees = 6, double pixelsPerDegree = 45, double maxSpeed = 1500)
        : m_dead(deadDegrees)
        , m_perDegree(pixelsPerDegree)
        , m_max(maxSpeed)
    {
    }

    bool on() const { return m_on; }

    // ZL and ZR together. Returns whether tilting is on now.
    bool toggle()
    {
        m_on = !m_on;
        m_rest = false;
        return m_on;
    }
    void stop() { m_on = false; }

    // Pixels to scroll for dtMs at this pose, down positive, 0 when off, still resting or inside
    // the dead zone. The first pose after toggle() is the rest.
    double step(double pitchDegrees, double dtMs, bool invert = false)
    {
        if (!m_on)
            return 0;
        if (!m_rest) {
            m_rest = true;
            m_restPitch = pitchDegrees;
        }
        m_delta = pitchDegrees - m_restPitch;
        while (m_delta > 180)
            m_delta -= 360;
        while (m_delta < -180)
            m_delta += 360;
        double beyond = std::fabs(m_delta) - m_dead;
        if (beyond <= 0)
            return 0;
        double speed = std::min(m_max, beyond * m_perDegree);
        m_speed = (m_delta < 0) != invert ? -speed : speed;
        return m_speed * dtMs / 1000;
    }

    double delta() const { return m_delta; }
    double speed() const { return m_speed; }

private:
    double m_dead;
    double m_perDegree;
    double m_max;
    bool m_on { false };
    bool m_rest { false };
    double m_restPitch { 0 };
    double m_delta { 0 };
    double m_speed { 0 };
};

// What the console runs each read: the pad's accelerometer in, pixels to scroll out. The gap
// between reads is capped at maxGapMs so a stalled frame doesn't jump the page, and the first read
// after a toggle has no gap. Tests feed it the same numbers the pad gives.
class TiltPad {
public:
    explicit TiltPad(double maxGapMs = 100)
        : m_maxGap(maxGapMs)
    {
    }

    TiltScroll& model() { return m_model; }
    const TiltScroll& model() const { return m_model; }
    bool on() const { return m_model.on(); }
    // Pixels scrolled since the last toggle, whichever way.
    double scrolled() const { return m_scrolled; }

    // ZL and ZR together. Returns whether tilting is on now.
    bool toggle()
    {
        m_at = 0;
        m_scrolled = 0;
        return m_model.toggle();
    }

    // accY and accZ from VPADStatus.accelorometer.acc at nowMs. Down positive.
    double read(double accY, double accZ, double nowMs)
    {
        if (!m_model.on())
            return 0;
        double dt = m_at > 0 ? std::min(nowMs - m_at, m_maxGap) : 0;
        m_at = nowMs;
        double pixels = m_model.step(tiltDegrees(accY, accZ), dt);
        m_scrolled += std::fabs(pixels);
        return pixels;
    }

private:
    TiltScroll m_model;
    double m_maxGap;
    double m_at { 0 };
    double m_scrolled { 0 };
};

// The rails and the frame fade in as tilting starts and out as it ends, in the layouts' 15 frames
// of the browser's 60 a second.
class TiltFade {
public:
    explicit TiltFade(double frames = 15)
        : m_frames(frames)
    {
    }

    bool update(bool on, double now)
    {
        if (on == m_on)
            return false;
        m_on = on;
        m_since = now;
        m_ever = true;
        return true;
    }
    bool wanted() const { return m_on; }
    double frame(double now) const { return std::clamp((now - m_since) * 60 / 1000, 0.0, m_frames); }
    bool visible(double now) const { return m_on || (m_ever && frame(now) < m_frames); }
    bool animating(double now) const { return m_ever && frame(now) < m_frames; }
    // Where the frame's Wait loop is, in frames of loopFrames.
    double waitFrame(double now, double loopFrames) const { return std::fmod(std::max(0.0, now - m_since) * 60 / 1000, loopFrames); }

private:
    double m_frames;
    double m_since { 0 };
    bool m_on { false };
    bool m_ever { false };
};

// ZL and ZR as one press or two. A button waits for the other for windowMs before it counts alone,
// so tab switching by one of them lags that long and the pair never switches a tab.
class ShoulderPair {
public:
    struct Out {
        bool chord { false };
        uint32_t single { 0 };
    };

    explicit ShoulderPair(double windowMs = 80)
        : m_window(windowMs)
    {
    }

    // pressed is the buttons that went down this read; zl and zr are the two bits to look at.
    Out step(uint32_t pressed, uint32_t zl, uint32_t zr, double nowMs)
    {
        Out out;
        if (m_pending && nowMs - m_since >= m_window) {
            out.single = m_pending;
            m_pending = 0;
        }
        uint32_t now = pressed & (zl | zr);
        if (!now)
            return out;
        uint32_t seen = m_pending | now;
        if ((seen & zl) && (seen & zr)) {
            m_pending = 0;
            out.chord = true;
            return out;
        }
        if (!m_pending)
            m_since = nowMs;
        m_pending = seen;
        return out;
    }

    bool waiting() const { return m_pending != 0; }
    void cancel() { m_pending = 0; }

private:
    double m_window;
    double m_since { 0 };
    uint32_t m_pending { 0 };
};

} // namespace BiscottiWeb
