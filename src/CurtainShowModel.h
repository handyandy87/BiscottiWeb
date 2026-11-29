// The curtain's flourish when X is held to open it: the spotlights swing in and sweep over the shut
// drapes while the drum rolls for as long as X is down. Letting go is the hit: the drapes open, the
// stars are thrown over the page and the spotlights point at the middle and go back to sweeping
// until they fade. As plain numbers the Mac checks. A frame is 1/60 s.

#pragma once

#include <algorithm>
#include <cmath>

namespace BiscottiWeb {

// The frame counts of SpotLight's and Effect's animations, which CurtainShow.cpp checks against the
// layouts.
struct ShowFrames {
    double fadeIn { 20 };
    double swingIn { 20 };
    double sweepLoop { 250 };
    double toCenter { 40 };
    double fromCenter { 205 };
    double stars { 60 };
};

// SE_SF_DRUM_LP's sequence ties its notes into one voice, then jumps back to its second note and
// repeats the rest, 300 ticks in at 140 beats a minute and 48 ticks to the beat.
constexpr double kDrumRollLoopMs = 300 * 60000.0 / (140 * 48);

// The show on a clock in milliseconds: it starts when X has been held long enough, goes on as long as
// X is down, and ends on its own a while after the release.
class CurtainShowModel {
public:
    explicit CurtainShowModel(const ShowFrames& frames = { })
        : m_frames(frames)
    {
    }

    // The frame the spotlights turn to the middle on after a release at frame release: the release,
    // or the end of the swing in when that comes later.
    double centerFrame(double release) const { return std::max(release, m_frames.swingIn); }
    // The frame the spotlights have faded out and the show is over.
    double endFrame(double release) const { return centerFrame(release) + m_frames.toCenter + m_frames.fromCenter; }

    enum class Move { StartToWait, Wait, WaitToCenter, CenterToWait };

    struct Pose {
        bool active { false };
        // Whether the drapes are open at this frame, from the release on.
        bool open { false };
        Move move { Move::StartToWait };
        // Frame into move's animation.
        double moveFrame { 0 };
        // Frame of Transparency_In: up over the first fadeIn frames, down over the last.
        double fade { 0 };
        // Frame of the stars' Effect, -1 while they're not thrown.
        double stars { -1 };
    };

    // release is the frame X came up on, or negative while it's still down: the spotlights then sweep
    // for as long as it takes.
    Pose pose(double frame, double release = -1) const
    {
        Pose pose;
        bool released = release >= 0;
        if (frame < 0 || (released && frame >= endFrame(release)))
            return pose;
        pose.active = true;
        pose.open = released && frame >= release;
        double swing = m_frames.swingIn;
        double center = centerFrame(release);
        if (frame < swing) {
            pose.move = Move::StartToWait;
            pose.moveFrame = frame;
        } else if (!released || frame < center) {
            pose.move = Move::Wait;
            pose.moveFrame = std::fmod(frame - swing, m_frames.sweepLoop);
        } else if (frame < center + m_frames.toCenter) {
            pose.move = Move::WaitToCenter;
            pose.moveFrame = frame - center;
        } else {
            pose.move = Move::CenterToWait;
            pose.moveFrame = frame - center - m_frames.toCenter;
        }
        pose.fade = released ? std::min({ frame, endFrame(release) - frame, m_frames.fadeIn }) : std::min(frame, m_frames.fadeIn);
        if (pose.open && frame - release < m_frames.stars)
            pose.stars = frame - release;
        return pose;
    }

private:
    ShowFrames m_frames;
};

// What the show is doing, by the clock: the run the session keeps from the start to the end, which
// the Mac steps with a fake one.
class CurtainShowRun {
public:
    enum class Phase { Idle, Rolling, Open };

    explicit CurtainShowRun(const ShowFrames& frames = { })
        : m_model(frames)
    {
    }

    // 1/60 s in milliseconds.
    static constexpr double kFrameMs = 1000.0 / 60;

    Phase phase() const { return m_phase; }
    bool active() const { return m_phase != Phase::Idle; }
    // The show's own start and release, in milliseconds, -1 while there isn't one.
    double startedAt() const { return m_phase == Phase::Idle ? -1 : m_start; }
    double releasedAt() const { return m_phase == Phase::Open ? m_release : -1; }

    void start(double now)
    {
        m_phase = Phase::Rolling;
        m_start = now;
        m_release = -1;
    }

    // X came up. False when the show wasn't rolling.
    bool release(double now)
    {
        if (m_phase != Phase::Rolling)
            return false;
        m_phase = Phase::Open;
        m_release = now;
        return true;
    }

    // Puts the show away, whatever it was doing.
    void cancel() { m_phase = Phase::Idle; }

    // Frame into the show at now.
    double frame(double now) const { return (now - m_start) / kFrameMs; }

    CurtainShowModel::Pose pose(double now) const
    {
        if (m_phase == Phase::Idle)
            return { };
        return m_model.pose(frame(now), m_phase == Phase::Open ? (m_release - m_start) / kFrameMs : -1);
    }

    // Ends the show once its last frame is past. True on the step that ends it.
    bool step(double now)
    {
        if (m_phase == Phase::Idle || pose(now).active)
            return false;
        m_phase = Phase::Idle;
        return true;
    }

    const CurtainShowModel& model() const { return m_model; }

private:
    CurtainShowModel m_model;
    Phase m_phase { Phase::Idle };
    double m_start { 0 };
    double m_release { -1 };
};

} // namespace BiscottiWeb
