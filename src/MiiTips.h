// What the Mii by the toolbar says in MiiTipsDrc's balloon: a greeting for the time or the day, or the
// next of the browser's tips, one per start for the first kTipStarts starts, and the two-hour notice.
// Labels name the console browser's Balloon_* messages.

#pragma once

#include <cstdint>
#include <cstdio>
#include <string>

namespace BiscottiWeb {

struct MiiTip {
    const char* label;
};

// The tips in the order a start shows them.
inline constexpr MiiTip kMiiTips[] = {
    { "Balloon_Tips_Bookmark" },
    { "Balloon_Tips_History" },
    { "Balloon_Tips_TabChange" },
    { "Balloon_Tips_AreaZoom" },
    { "Balloon_Tips_BookmarkKeyPush" },
    { "Balloon_Tips_BlinderClose" },
    { "Balloon_Tips_ScrollOrZoom" },
    { "Balloon_Tips_TabDelete" },
    { "Balloon_Tips_StringSelectMode" },
    { "Balloon_Tips_GyroScroll" },
    { "Balloon_Tips_BlinderGorgeousOpen" },
    { "Balloon_Tips_Manual" },
    { "Balloon_Tips_HomeButton" },
};

inline constexpr MiiTip kTipNewYear { "Balloon_Time_NewYear" };
inline constexpr MiiTip kTipComeBack { "Balloon_Time_ComeBack" };
inline constexpr MiiTip kTipMorning { "Balloon_Time_Morning" };
inline constexpr MiiTip kTipNoon { "Balloon_Time_Noon" };
inline constexpr MiiTip kTipNight { "Balloon_Time_Night" };
inline constexpr MiiTip kTipLongPlay { "Balloon_Time_LongPlay" };

// Starts that get a tip; later starts get greetings only.
constexpr int kTipStarts = 20;
// Away this long and the greeting is ComeBack, in seconds.
constexpr int64_t kComeBackSeconds = 14 * 24 * 3600;
// Browsing this long in one start brings LongPlay, in ms.
constexpr double kLongPlayMs = 2 * 3600 * 1000.0;

// What tips.txt keeps: starts so far, the next tip, and when the last start was (seconds since 1970).
struct TipsRecord {
    int starts { 0 };
    int next { 0 };
    int64_t lastStart { 0 };
};

inline TipsRecord parseTipsRecord(const std::string& text)
{
    TipsRecord record;
    long long last = 0;
    if (std::sscanf(text.c_str(), "starts %d\nnext %d\nlast %lld", &record.starts, &record.next, &last) == 3 && record.starts >= 0 && record.next >= 0 && record.next < 1000)
        record.lastStart = last;
    else
        record = {};
    return record;
}

inline std::string formatTipsRecord(const TipsRecord& record)
{
    char line[96];
    std::snprintf(line, sizeof line, "starts %d\nnext %d\nlast %lld\n", record.starts, record.next, static_cast<long long>(record.lastStart));
    return line;
}

// Which tips a start can show: the ones whose control is on.
struct TipsAllowed {
    bool tiltScroll { true };
    bool curtainShow { true };
    bool holdB { true };
    bool manual { true };
    bool textSelect { true };
};

inline bool tipAllowed(const MiiTip& tip, const TipsAllowed& allowed)
{
    std::string label = tip.label;
    if (label == "Balloon_Tips_GyroScroll")
        return allowed.tiltScroll;
    if (label == "Balloon_Tips_BlinderGorgeousOpen")
        return allowed.curtainShow;
    if (label == "Balloon_Tips_TabDelete")
        return allowed.holdB;
    if (label == "Balloon_Tips_Manual")
        return allowed.manual;
    if (label == "Balloon_Tips_StringSelectMode")
        return allowed.textSelect;
    return true;
}

// The start's balloon, or nullptr for none, from the local time and the record, which it moves on.
// month is 1 to 12, hour 0 to 23, now in seconds since 1970.
inline const MiiTip* pickStartTip(TipsRecord& record, int month, int day, int hour, int64_t now, const TipsAllowed& allowed)
{
    bool away = record.lastStart > 0 && now - record.lastStart >= kComeBackSeconds;
    ++record.starts;
    record.lastStart = now;
    if (month == 1 && day == 1)
        return &kTipNewYear;
    if (away)
        return &kTipComeBack;
    if (record.starts <= kTipStarts) {
        constexpr int count = static_cast<int>(sizeof kMiiTips / sizeof kMiiTips[0]);
        for (int i = 0; i < count; ++i) {
            const MiiTip& tip = kMiiTips[(record.next + i) % count];
            if (tipAllowed(tip, allowed)) {
                record.next = (record.next + i + 1) % count;
                return &tip;
            }
        }
    }
    if (hour >= 5 && hour < 10)
        return &kTipMorning;
    if (hour >= 11 && hour < 13)
        return &kTipNoon;
    if (hour >= 17 && hour < 21)
        return &kTipNight;
    return nullptr;
}

// How many lines a tip has, for the balloon's 1Line to 4Line poses.
inline int tipLines(const char* text)
{
    int lines = 1;
    for (const char* c = text; *c; ++c)
        lines += *c == '\n';
    return lines;
}

// The balloon's life: In, then Wait for holdMs, then Out, or Out early on a tap. Frames are the
// browser's 60 a second.
class TipBalloonTimer {
public:
    TipBalloonTimer(double inFrames, double outFrames, double holdMs)
        : m_in(inFrames)
        , m_out(outFrames)
        , m_hold(holdMs)
    {
    }

    enum class Phase { Hidden, In, Wait, Out };

    void show(double now)
    {
        m_shownAt = now;
        m_outAt = now + m_in * 1000 / 60 + m_hold;
    }
    // A tap or a screen change takes it down early. False when it wasn't up.
    bool dismiss(double now)
    {
        if (phase(now) == Phase::Hidden || phase(now) == Phase::Out)
            return false;
        m_outAt = now;
        return true;
    }
    Phase phase(double now) const
    {
        if (m_shownAt < 0 || now < m_shownAt)
            return Phase::Hidden;
        if (now >= m_outAt)
            return now < m_outAt + m_out * 1000 / 60 ? Phase::Out : Phase::Hidden;
        return now < m_shownAt + m_in * 1000 / 60 ? Phase::In : Phase::Wait;
    }
    // The frame in the phase it's in; Wait counts from the end of In.
    double frame(double now) const
    {
        switch (phase(now)) {
        case Phase::In:
            return (now - m_shownAt) * 60 / 1000;
        case Phase::Wait:
            return (now - m_shownAt) * 60 / 1000 - m_in;
        case Phase::Out:
            return (now - m_outAt) * 60 / 1000;
        default:
            return 0;
        }
    }
    bool visible(double now) const { return phase(now) != Phase::Hidden; }

private:
    double m_in;
    double m_out;
    double m_hold;
    double m_shownAt { -1 };
    double m_outAt { 0 };
};

} // namespace BiscottiWeb
