// When the shell's stock state animations run. PressMotion turns what a touch holds and what it
// used into the Select, Unselect and Decide each button plays, and PresenceMotion turns a bar or
// board coming and going into its In, its Out and the loop between. Plain C++ so the Mac can test
// it; the layouts' frame counts come in from the caller.
#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <optional>
#include <vector>

namespace BiscottiWeb {

// Layout animations move a frame each 60th of a second.
constexpr double kStateFramesPerMs = 60 / 1000.0;

class PressMotion {
public:
    // KeyDecide is a press from a GamePad button, Select and Decide in one, and KeyInvalid is the
    // flash of a button pressed that can't be used.
    enum class Kind { Select, Unselect, Decide, KeyDecide, KeyInvalid };

    struct Pose {
        Kind kind;
        // Frames into the animation, from its first.
        float frame;
        // Select stays on its last frame while the finger is down.
        bool held;
    };

    // The longest of the buttons' Select, Unselect and Decide, and of their KeyDecide and
    // KeyInvalid, in frames.
    static constexpr float kLongest = 8;
    static constexpr float kLongestKey = 10;

    // held is what the touch has down now and decided what it used since the last update, both -1
    // for none. A button let go goes on to Decide if it was the one used and to Unselect if not.
    void update(int held, int decided, double now)
    {
        for (auto& entry : m_entries) {
            if (entry.held && entry.key != held) {
                entry.held = false;
                entry.kind = entry.key == decided ? Kind::Decide : Kind::Unselect;
                entry.since = now;
            }
        }
        if (decided >= 0 && !has(decided))
            m_entries.push_back({ decided, Kind::Decide, now, false });
        if (held >= 0 && !holding(held)) {
            drop(held);
            m_entries.push_back({ held, Kind::Select, now, true });
        }
        m_entries.erase(std::remove_if(m_entries.begin(), m_entries.end(), [&](const Entry& entry) { return !entry.held && age(entry, now) >= lasts(entry); }),
            m_entries.end());
    }

    // A button pressed from a GamePad button, a refused one when invalid. It plays over any
    // animation the button was in.
    void key(int key, bool invalid, double now)
    {
        drop(key);
        m_entries.push_back({ key, invalid ? Kind::KeyInvalid : Kind::KeyDecide, now, false });
    }

    // What a button plays at now, nothing once its animation is over. framesOf says how long the
    // layout's animation of that kind is.
    std::optional<Pose> pose(int key, double now, const std::function<float(Kind)>& framesOf) const
    {
        for (const auto& entry : m_entries) {
            if (entry.key != key)
                continue;
            float frames = framesOf(entry.kind);
            float frame = age(entry, now);
            if (entry.held)
                return Pose { entry.kind, std::min(frame, frames), true };
            if (frame >= frames)
                return std::nullopt;
            return Pose { entry.kind, frame, false };
        }
        return std::nullopt;
    }

    // Whether a button is still between its frames, so the next draw has to move it on.
    bool running(double now) const
    {
        for (const auto& entry : m_entries) {
            if (age(entry, now) < lasts(entry))
                return true;
        }
        return false;
    }

    void clear() { m_entries.clear(); }
    void drop(int key)
    {
        m_entries.erase(std::remove_if(m_entries.begin(), m_entries.end(), [&](const Entry& entry) { return entry.key == key; }), m_entries.end());
    }

private:
    struct Entry {
        int key;
        Kind kind;
        double since;
        bool held;
    };

    bool has(int key) const
    {
        return std::any_of(m_entries.begin(), m_entries.end(), [&](const Entry& entry) { return entry.key == key; });
    }
    bool holding(int key) const
    {
        return std::any_of(m_entries.begin(), m_entries.end(), [&](const Entry& entry) { return entry.key == key && entry.held; });
    }
    static float lasts(const Entry& entry) { return entry.kind == Kind::KeyDecide || entry.kind == Kind::KeyInvalid ? kLongestKey : kLongest; }
    static float age(const Entry& entry, double now) { return static_cast<float>(std::max(0.0, now - entry.since) * kStateFramesPerMs); }

    std::vector<Entry> m_entries;
};

class PresenceMotion {
public:
    enum class Phase { Hidden, In, Shown, Out };

    struct Pose {
        Phase phase;
        // Frames into In or Out, and into the whole time since it came, for what repeats while it shows.
        float frame;
        float shown;
    };

    // immediate puts it straight to shown or hidden, for the first draw.
    void update(bool want, double now, bool immediate = false)
    {
        if (want == m_on && !immediate)
            return;
        m_on = want;
        m_since = now;
        m_instant = immediate;
        if (want) {
            m_cameAt = now;
            m_ever = true;
        }
    }

    // Where it is at now. inFrames and outFrames are the layout's In and Out.
    Pose pose(double now, float inFrames, float outFrames) const
    {
        float since = static_cast<float>(std::max(0.0, now - m_since) * kStateFramesPerMs);
        float shown = static_cast<float>(std::max(0.0, now - m_cameAt) * kStateFramesPerMs);
        if (m_on) {
            if (m_instant || since >= inFrames)
                return { Phase::Shown, 0, shown };
            return { Phase::In, since, shown };
        }
        if (!m_ever || m_instant || since >= outFrames)
            return { Phase::Hidden, 0, 0 };
        return { Phase::Out, since, shown };
    }

    // Whether it draws at all at now.
    bool visible(double now, float inFrames, float outFrames) const { return pose(now, inFrames, outFrames).phase != Phase::Hidden; }

    // Whether it's between In and Shown or Shown and Out, or repeats while it shows.
    bool moving(double now, float inFrames, float outFrames, bool repeats) const
    {
        auto at = pose(now, inFrames, outFrames);
        return at.phase == Phase::In || at.phase == Phase::Out || (repeats && at.phase == Phase::Shown);
    }

    bool on() const { return m_on; }

private:
    bool m_on { false };
    bool m_ever { false };
    bool m_instant { false };
    double m_since { 0 };
    double m_cameAt { 0 };
};

// The top bar's loading controls: the progress fill's InProgBar and OutProgBar and the stop and reload
// marks' Toggle, each 5 frames. Both follow where the load says they go, a frame per frame, from where
// they are, so a load that starts or ends partway turns them around without a jump.
class LoadingMotion {
public:
    static constexpr float kFrames = 5;

    // The Toggle frame, 0 with the stop mark showing and kFrames with the reload mark.
    float toggle() const { return m_toggle; }
    // How far the progress fill is in, 0 gone to kFrames full: its InProgBar frame, or kFrames minus its
    // OutProgBar frame.
    float bar() const { return m_bar; }

    // Whether either is short of where loading sends it.
    bool moving(bool loading) const
    {
        return loading ? m_toggle > 0 || m_bar < kFrames : m_toggle < kFrames || m_bar > 0;
    }

    // Moves them for the time since the last call. Off, and on the first call, they go to their ends at once.
    void step(bool loading, double now, bool on)
    {
        // Time since the last call counts only while they were moving; at rest it was idle time.
        float frames = m_at < 0 || !on ? kFrames
            : moving(m_loading)        ? static_cast<float>(std::max(0.0, now - m_at) * kStateFramesPerMs)
                                       : 0.0f;
        m_at = now;
        m_loading = loading;
        m_toggle = loading ? std::max(0.0f, m_toggle - frames) : std::min(kFrames, m_toggle + frames);
        m_bar = loading ? std::min(kFrames, m_bar + frames) : std::max(0.0f, m_bar - frames);
    }

private:
    float m_toggle { kFrames };
    float m_bar { 0 };
    double m_at { -1 };
    bool m_loading { false };
};

} // namespace BiscottiWeb
