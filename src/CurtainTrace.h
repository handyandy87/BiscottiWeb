// BISCOTTI_WEB_CURTAIN_TRACE=1: lines about the curtain show's frames and its drum voice, for
// tools/curtain-trace.py. Every line starts with "ctrace" and a kind and carries t, the ms into the
// show, so the tool lines them up on one clock. As plain numbers the Mac checks.
//
//   ctrace start rate=<Hz> loop=<ms>                 once, when the show starts
//   ctrace gap <ms> t=<ms> f=<frame>                 a main loop frame that took over 20 ms
//   ctrace v <t>:<offset> <t>:<offset> ...           the voice's frame offset, up to 10 samples a line
//   ctrace wrap t=<ms> from=<offset> to=<offset>     the offset went back
//   ctrace ax <n> in <ms> t=<ms>                     AX frame callbacks since the last such line
//   ctrace capped <n> t=<ms>                         lines left out for the cap
//   ctrace end t=<ms>
//
// At most kMaxLinesPerSecond lines a second; a line that doesn't fit is counted and the count goes
// out on the next one that does.

#pragma once

#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

namespace BiscottiWeb {

class CurtainTrace {
public:
    static constexpr double kGapMs = 20;
    static constexpr unsigned kSamplesPerLine = 10;
    static constexpr unsigned kMaxLinesPerSecond = 20;

    // The show starts: rate is the roll's sample rate, loopMs where it repeats from and axFrames AX's
    // count of frame callbacks now.
    void begin(double now, uint32_t rate, double loopMs, uint32_t axFrames, std::vector<std::string>& out)
    {
        reset();
        m_began = true;
        m_showStart = now;
        m_lastFrame = now;
        m_axAt = now;
        m_axSeen = axFrames;
        char line[96];
        std::snprintf(line, sizeof(line), "ctrace start rate=%u loop=%.0f", static_cast<unsigned>(rate), loopMs);
        emit(now, line, out);
    }

    // Once per main loop frame while the show plays. offset is the voice's frame offset, -1 when it
    // has none, and axFrames AX's running count of frame callbacks.
    void frame(double now, double showFrame, int64_t offset, uint32_t axFrames, std::vector<std::string>& out)
    {
        if (!m_began)
            return;
        const double t = now - m_showStart;
        const double gap = now - m_lastFrame;
        m_lastFrame = now;
        char line[128];
        if (gap > kGapMs) {
            std::snprintf(line, sizeof(line), "ctrace gap %.0f t=%.0f f=%.1f", gap, t, showFrame);
            emit(now, line, out);
        }
        if (offset >= 0) {
            if (m_lastOffset >= 0 && offset < m_lastOffset) {
                flushSamples(now, out);
                std::snprintf(line, sizeof(line), "ctrace wrap t=%.0f from=%lld to=%lld", t, static_cast<long long>(m_lastOffset),
                    static_cast<long long>(offset));
                emit(now, line, out);
            }
            m_lastOffset = offset;
            std::snprintf(line, sizeof(line), " %.0f:%lld", t, static_cast<long long>(offset));
            m_samples += line;
            if (++m_sampleCount >= kSamplesPerLine)
                flushSamples(now, out);
        }
        if (now - m_axAt >= 1000) {
            std::snprintf(line, sizeof(line), "ctrace ax %u in %.0f t=%.0f", static_cast<unsigned>(axFrames - m_axSeen), now - m_axAt, t);
            m_axSeen = axFrames;
            m_axAt = now;
            emit(now, line, out);
        }
    }

    void end(double now, std::vector<std::string>& out)
    {
        if (!m_began)
            return;
        flushSamples(now, out);
        char line[48];
        std::snprintf(line, sizeof(line), "ctrace end t=%.0f", now - m_showStart);
        emit(now, line, out);
        m_began = false;
    }

    bool running() const { return m_began; }

private:
    void reset()
    {
        m_lastOffset = -1;
        m_samples.clear();
        m_sampleCount = 0;
        m_windowStart = -1e9;
        m_inWindow = 0;
        m_dropped = 0;
    }

    void flushSamples(double now, std::vector<std::string>& out)
    {
        if (!m_sampleCount)
            return;
        std::string line = "ctrace v" + m_samples;
        m_samples.clear();
        m_sampleCount = 0;
        emit(now, line, out);
    }

    void emit(double now, const std::string& line, std::vector<std::string>& out)
    {
        if (now - m_windowStart >= 1000) {
            m_windowStart = now;
            m_inWindow = 0;
        }
        if (m_inWindow >= kMaxLinesPerSecond) {
            ++m_dropped;
            return;
        }
        if (m_dropped) {
            char note[64];
            std::snprintf(note, sizeof(note), "ctrace capped %u t=%.0f", m_dropped, now - m_showStart);
            m_dropped = 0;
            out.push_back(note);
            ++m_inWindow;
            if (m_inWindow >= kMaxLinesPerSecond) {
                ++m_dropped;
                return;
            }
        }
        ++m_inWindow;
        out.push_back(line);
    }

    bool m_began { false };
    double m_showStart { 0 };
    double m_lastFrame { 0 };
    double m_axAt { 0 };
    uint32_t m_axSeen { 0 };
    int64_t m_lastOffset { -1 };
    std::string m_samples;
    unsigned m_sampleCount { 0 };
    double m_windowStart { -1e9 };
    unsigned m_inWindow { 0 };
    unsigned m_dropped { 0 };
};

} // namespace BiscottiWeb
