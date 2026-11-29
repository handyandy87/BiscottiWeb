// How the toolbar's Mii moves: a slow sway from side to side with a small bob, and the hop the
// toolbar's Decide animation gives N_AnimMii when the bookmarks button is pressed. The console
// browser's Mii is a 3D figure with a book; this moves the face picture the same way its Wait and
// Decide do, and carries it between the toolbar and the open book the way ReadBookMark and
// CloseBookMark carry the figure's head. Plain C++ so the Mac can test it.

#pragma once

#include <algorithm>
#include <cmath>

namespace BiscottiWeb {

struct MiiPose {
    // Degrees, clockwise, about the bottom middle of the picture.
    float angle { 0 };
    // Pixels up.
    float lift { 0 };
};

// The Wait animation's loop, in 60ths of a second.
constexpr double kMiiSwayFrames = 160;
// How far the sway leans either way, and the bob's height at the middle of each lean.
constexpr float kMiiSwayDegrees = 3;
constexpr float kMiiBob = 1;
// The Decide hop: 3 up by frame 4 and back by 8.
constexpr double kMiiHopFrames = 8;
constexpr float kMiiHop = 3;

// The pose at now, in milliseconds. tappedAt is when the bookmarks button was let go, 0 for never.
inline MiiPose miiPose(double now, double tappedAt)
{
    constexpr double kPi = 3.14159265358979323846;
    double frames = now * 60 / 1000;
    double turn = std::fmod(frames, kMiiSwayFrames) / kMiiSwayFrames;
    MiiPose pose;
    pose.angle = kMiiSwayDegrees * static_cast<float>(std::sin(2 * kPi * turn));
    // Lowest standing straight, highest at either lean.
    pose.lift = kMiiBob * static_cast<float>((1 - std::cos(4 * kPi * turn)) / 2);
    if (tappedAt > 0 && now >= tappedAt) {
        double hop = (now - tappedAt) * 60 / 1000;
        if (hop < kMiiHopFrames) {
            double half = kMiiHopFrames / 2;
            pose.lift += kMiiHop * static_cast<float>(hop < half ? hop / half : (kMiiHopFrames - hop) / half);
        }
    }
    return pose;
}

// Whether the hop is still going at now.
inline bool miiHopping(double now, double tappedAt)
{
    return tappedAt > 0 && now >= tappedAt && now - tappedAt < kMiiHopFrames * 1000 / 60;
}

// The clips that carry the Mii between the toolbar's closed book and the bookmark book's open one,
// in 60ths of a second: ReadBookMark going in, CloseBookMark coming out, and WaitBookMark looping
// while the book is open.
constexpr double kMiiReadFrames = 35;
constexpr double kMiiCloseFrames = 25;
constexpr double kMiiBookWaitFrames = 200;
// ReadBookMarkFirst, the clip for the book's long first opening, which the going-in clip is
// stretched to.
constexpr double kMiiReadFirstFrames = 77;
// How far the idle lean goes either way while the book is open, and the bob's height.
constexpr float kMiiBookSwayDegrees = 3;
constexpr float kMiiBookBob = 1;

// Where the Mii is between the two places. rise is how high the head is: 0 at the toolbar's, 1 at
// the book's, past either while the head springs. size and open go 0 to 1 over the move, the
// picture growing and the book unfolding.
struct MiiForm {
    float rise { 0 };
    float size { 0 };
    float open { 0 };
    MiiPose pose;
};

// Where the clips put the head, every 2 frames from 0: the rise the way MiiForm has it and the roll
// in degrees, clockwise. Both are the figure's head bone in MiiAnim, measured against the toolbar
// and the book's resting heights.
inline constexpr float kReadRise[] = { 0, 0.9f, 2.23f, 2.31f, 2.04f, 1.73f, 1.42f, 1.17f, 1.02f, 1, 1, 1, 1, 1, 1, 1, 1, 1 };
inline constexpr float kReadRoll[] = { 0.8f, -1, -5.1f, -6.7f, -7.1f, -6.9f, -6.1f, -4.8f, -3.1f, -1.3f, 0.4f, 1.8f, 2.8f, 3.3f, 3.2f, 2.6f, 1.9f, 1.3f };
inline constexpr float kCloseRise[] = { 1, 1.15f, 1.52f, 1.97f, 2.36f, 2.55f, 2.12f, 0.33f, -0.94f, -1.08f, -0.86f, -0.42f, -0.05f };
inline constexpr float kCloseRoll[] = { 1.3f, 0.9f, -1.3f, -3.1f, -2.7f, -0.9f, 0.5f, 0.7f, 0.7f, 0.8f, 0.8f, 0.8f, 0.8f };
// How far down the head may dip going out, so the face stays on the screen.
constexpr float kMiiLowestRise = -0.6f;
// The roll the head has resting on the toolbar, which the clips' rolls are measured from.
constexpr float kMiiRestRoll = 0.8f;

inline float miiTable(const float* values, int count, double frame)
{
    double at = frame / 2;
    if (at <= 0)
        return values[0];
    if (at >= count - 1)
        return values[count - 1];
    int low = static_cast<int>(at);
    float part = static_cast<float>(at - low);
    return values[low] + (values[low + 1] - values[low]) * part;
}

inline float miiSmooth(double x)
{
    float t = x <= 0 ? 0.0f : x >= 1 ? 1.0f : static_cast<float>(x);
    return t * t * (3 - 2 * t);
}

// The Mii's move between the toolbar and the book. open and close start a clip at a time in
// milliseconds; form says where the Mii is at now. Nothing here waits on anything: a clip started
// while another runs takes over from where the Mii is.
class MiiTransition {
public:
    void open(double now, bool longWay = false) { start(now, true, longWay); }
    void close(double now) { start(now, false, false); }

    // tappedAt is the bookmarks button's hop, as miiPose has it.
    MiiForm form(double now, double tappedAt) const
    {
        MiiForm form = settled(now, tappedAt);
        if (m_blend) {
            float mix = miiSmooth((now - m_at) * 60 / 1000 / m_slow / kBlendFrames);
            if (mix < 1) {
                form.rise = m_from.rise + (form.rise - m_from.rise) * mix;
                form.size = m_from.size + (form.size - m_from.size) * mix;
                form.open = m_from.open + (form.open - m_from.open) * mix;
                form.pose.angle = m_from.pose.angle + (form.pose.angle - m_from.pose.angle) * mix;
                form.pose.lift = m_from.pose.lift + (form.pose.lift - m_from.pose.lift) * mix;
            }
        }
        return form;
    }

    // Whether the book's Mii is in its place and looping, with the book open.
    bool idling(double now) const { return m_started && m_book && frames(now) >= kMiiReadFrames; }
    bool moving(double now) const { return m_started && frames(now) < (m_book ? kMiiReadFrames : kMiiCloseFrames); }
    bool bookSide() const { return m_started && m_book; }

private:
    static constexpr double kBlendFrames = 6;
    // How long the toolbar's sway takes to come back in after the Mii has closed the book.
    static constexpr double kSwayInFrames = 10;

    // Frames into the clip, the long opening's slowed down.
    double frames(double now) const { return (now - m_at) * 60 / 1000 / m_slow; }

    MiiForm settled(double now, double tappedAt) const
    {
        if (!m_started)
            return { 0, 0, 0, miiPose(now, tappedAt) };
        double f = frames(now);
        MiiForm form;
        if (m_book) {
            if (f < kMiiReadFrames) {
                form.rise = miiTable(kReadRise, 18, f);
                form.size = miiSmooth(f / 16);
                form.open = miiSmooth((f - 2) / 14);
                form.pose.angle = miiTable(kReadRoll, 18, f) - kMiiRestRoll;
            } else {
                constexpr double kPi = 3.14159265358979323846;
                double turn = std::fmod(f - kMiiReadFrames, kMiiBookWaitFrames) / kMiiBookWaitFrames;
                form = { 1, 1, 1, { } };
                form.pose.angle = kReadRoll[17] - kMiiRestRoll + kMiiBookSwayDegrees * static_cast<float>(std::sin(2 * kPi * turn));
                form.pose.lift = kMiiBookBob * static_cast<float>((1 - std::cos(4 * kPi * turn)) / 2);
            }
            return form;
        }
        if (f < kMiiCloseFrames) {
            form.rise = std::max(miiTable(kCloseRise, 13, f), kMiiLowestRise);
            form.size = 1 - miiSmooth((f - 6) / 14);
            form.open = 1 - miiSmooth(f / 12);
            form.pose.angle = miiTable(kCloseRoll, 13, f) - kMiiRestRoll;
            return form;
        }
        form.pose = miiPose(now, tappedAt);
        float in = miiSmooth((f - kMiiCloseFrames) / kSwayInFrames);
        form.pose.angle *= in;
        form.pose.lift *= in;
        return form;
    }

    void start(double now, bool toBook, bool longWay)
    {
        // From where the Mii is if a clip is still going, so it doesn't jump.
        bool going = m_started && moving(now);
        MiiForm was = form(now, 0);
        m_blend = going;
        m_from = was;
        m_started = true;
        m_book = toBook;
        m_slow = toBook && longWay ? kMiiReadFirstFrames / kMiiReadFrames : 1;
        m_at = now;
    }

    bool m_started { false };
    bool m_book { false };
    bool m_blend { false };
    double m_at { 0 };
    double m_slow { 1 };
    MiiForm m_from;
};

} // namespace BiscottiWeb
